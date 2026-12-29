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
        if (models.Any(IsPlugin))
        {
            foreach (var model in models)
            {
                var tree = model.SyntaxTree;
                var changes = Registrations(model).ToArray();
                if (changes.Length == 0) continue;
                var dir = Directory.CreateDirectory(Path.Combine(output, originals.Count.ToString()));
                var file = Path.Combine(dir.FullName, Path.GetFileName(tree.FilePath));
                // Roslyn resolves #line paths from the intermediate copy when embedding source.
                var original = Path.GetRelativePath(dir.FullName, Path.GetFullPath(tree.FilePath));
                var text = $"#line 1 \"{original}\"\n" + tree.GetText().WithChanges(changes);
                if (!File.Exists(file) || File.ReadAllText(file) != text) File.WriteAllText(file, text);
                originals.Add(tree.FilePath);
                generated.Add(file);
                count += changes.Length;
            }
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
