using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.CSharp;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Text;

// Build tool only. Rewrite the active Harmony calls in intermediate copies so
// existing projects get checks on every update without edits to their sources.
public static class PrepareHookChecks
{
    public static int Generate(string output, string shared)
    {
        string[] Read(string name) => File.ReadAllLines(Path.Combine(output, name + ".txt"));
        var options = CSharpParseOptions.Default.WithLanguageVersion(LanguageVersion.Preview)
            .WithPreprocessorSymbols(Read("defines"));
        var trees = Read("sources").Select(path =>
            CSharpSyntaxTree.ParseText(File.ReadAllText(path), options, path)).ToArray();
        var originals = new List<string>();
        var generated = new List<string>();
        var count = 0;
        var compilation = CSharpCompilation.Create("Plugin", trees,
            Read("references").Select(path => MetadataReference.CreateFromFile(path)));
        var models = trees.Select(tree => compilation.GetSemanticModel(tree)).ToArray();
        var bep = models.Any(IsPlugin);
        var diagnostics = false;
        if (bep || compilation.GetTypeByMetadataName("MelonLoader.MelonMod") != null)
        {
            foreach (var model in models)
            {
                var tree = model.SyntaxTree;
                var hooks = bep ? Registrations(model).ToArray() : Array.Empty<TextChange>();
                count += hooks.Length;
                var starts = Diagnostics(model).ToArray();
                diagnostics |= starts.Length != 0;
                var changes = hooks.Concat(starts).OrderBy(c => c.Span.Start).ToArray();
                if (changes.Length == 0) continue;
                var dir = Directory.CreateDirectory(Path.Combine(output, originals.Count.ToString()));
                var file = Path.Combine(dir.FullName, Path.GetFileName(tree.FilePath));
                // Roslyn resolves #line paths from the intermediate copy when embedding source.
                var original = Path.GetRelativePath(dir.FullName, Path.GetFullPath(tree.FilePath));
                var text = $"#line 1 \"{original}\"\n" + tree.GetText().WithChanges(changes);
                if (!File.Exists(file) || File.ReadAllText(file) != text) File.WriteAllText(file, text);
                originals.Add(tree.FilePath);
                generated.Add(file);
            }
        }
        if (diagnostics)
        {
            var rules = File.ReadAllText(Path.Combine(shared, "..", "Native", "ModuleRules.inc"));
            var text = File.ReadAllText(Path.Combine(shared, "ModuleLog.cs")).Replace("/* ModuleRules.inc */", rules);
            var file = Path.Combine(Directory.CreateDirectory(Path.Combine(output, "Diagnostics")).FullName, "ModuleLog.cs");
            if (!File.Exists(file) || File.ReadAllText(file) != text) File.WriteAllText(file, text);
            generated.Add(file);
        }
        if (count > 0)
        {
            foreach (var name in new[] { "HookChecks.cs", "InspectHooks.cs", "CheckedHarmony.cs" })
            {
                var path = Path.Combine(shared, name);
                if (!trees.Any(t => String.Equals(Path.GetFullPath(t.FilePath), path, StringComparison.OrdinalIgnoreCase)))
                    generated.Add(path);
            }
        }
        File.WriteAllLines(Path.Combine(output, "originals.txt"), originals);
        File.WriteAllLines(Path.Combine(output, "generated.txt"), generated);
        return count;
    }

    private static IEnumerable<TextChange> Diagnostics(SemanticModel model)
    {
        foreach (var type in model.SyntaxTree.GetRoot().DescendantNodes().OfType<ClassDeclarationSyntax>())
        {
            var parent = model.GetDeclaredSymbol(type)?.BaseType;
            if (parent == null) continue;
            bool melon = parent.ToDisplayString() == "MelonLoader.MelonMod";
            bool mono = parent.Name == "BaseUnityPlugin";
            if (!melon && (!(mono || parent.Name == "BasePlugin") ||
                !parent.ContainingNamespace.ToDisplayString().StartsWith("BepInEx", StringComparison.Ordinal))) continue;
            var entries = melon ? new[] { "OnInitializeMelon", "OnEarlyInitializeMelon", "OnApplicationStart", "OnSceneWasInitialized" }
                : mono ? new[] { "Awake", "Start", "OnEnable" } : new[] { "Load" };
            var methods = type.Members.OfType<MethodDeclarationSyntax>();
            foreach (var entry in entries)
            {
                var method = methods.FirstOrDefault(m => m.Identifier.ValueText == entry && m.Body != null &&
                    !m.Modifiers.Any(SyntaxKind.StaticKeyword));
                if (method == null) continue;
                string sink = melon ? "base.LoggerInstance.Msg" : mono ? "base.Logger.LogInfo" : "base.Log.LogInfo";
                yield return new TextChange(new TextSpan(method.Body.OpenBraceToken.Span.End, 0),
                    " global::UltrawideModuleLog.Start(__uwLine => " + sink + "(__uwLine));");
                break;
            }
        }
    }

    private static bool IsPlugin(SemanticModel model) =>
        model.SyntaxTree.GetRoot().DescendantNodes().OfType<AttributeSyntax>()
            .Any(a => model.GetTypeInfo(a).Type?.ToDisplayString() == "BepInEx.BepInPlugin");

    private static bool HasExplicitChecks(SemanticModel model, InvocationExpressionSyntax call)
    {
        var method = call.Ancestors().OfType<BaseMethodDeclarationSyntax>().FirstOrDefault();
        if (method == null) return false;
        var nodes = method.DescendantNodes().ToArray();
        return nodes.OfType<ObjectCreationExpressionSyntax>()
            .Any(c => model.GetTypeInfo(c).Type?.ToDisplayString() == "Ultrawide.HookChecks") &&
            nodes.OfType<InvocationExpressionSyntax>().Any(c =>
                c.Expression is MemberAccessExpressionSyntax access &&
                (access.Name.Identifier.ValueText == "Check" || access.Name.Identifier.ValueText == "CheckHooks"));
    }

    private static IEnumerable<TextChange> Registrations(SemanticModel model)
    {
        const string wrapper = "global::Ultrawide.CheckedHarmony.";
        string Owner(InvocationExpressionSyntax call) =>
            model.GetSymbolInfo(call).Symbol?.ContainingType?.ToDisplayString();
        foreach (var call in model.SyntaxTree.GetRoot().DescendantNodes().OfType<InvocationExpressionSyntax>())
        {
            var access = call.Expression as MemberAccessExpressionSyntax;
            var name = (access?.Name ?? call.Expression as SimpleNameSyntax)?.Identifier.ValueText;
            if (name != "CreateAndPatchAll" && name != "PatchAll" && name != "Patch") continue;
            var owner = Owner(call);
            if (owner != "HarmonyLib.Harmony" && owner != "HarmonyLib.PatchClassProcessor") continue;

            // A starter or migrated batch already lists its required callbacks.
            // Merely linking the helper never disables automatic checks.
            if (HasExplicitChecks(model, call)) continue;

            if (name == "CreateAndPatchAll")
            {
                yield return new TextChange(call.Expression.Span, wrapper + name);
                continue;
            }
            if (access == null)
                throw new InvalidOperationException("Use explicit HookChecks for this Harmony call in " + model.SyntaxTree.FilePath);
            if (owner == "HarmonyLib.PatchClassProcessor")
            {
                if (!(access.Expression is InvocationExpressionSyntax create) ||
                    !(create.Expression is MemberAccessExpressionSyntax factory) ||
                    factory.Name.Identifier.ValueText != "CreateClassProcessor" || Owner(create) != "HarmonyLib.Harmony")
                    throw new InvalidOperationException("Add explicit HookChecks for the stored processor in " + model.SyntaxTree.FilePath);
                yield return new TextChange(call.Span, wrapper + "PatchClass(" + factory.Expression + ", " +
                    create.ArgumentList.Arguments + ")");
                continue;
            }
            // Pass the original receiver and arguments once, in evaluation order.
            var start = TextSpan.FromBounds(access.SpanStart, call.ArgumentList.OpenParenToken.Span.End);
            yield return new TextChange(start, wrapper + name + "(" + access.Expression +
                (call.ArgumentList.Arguments.Count > 0 ? ", " : ""));
        }
    }
}
