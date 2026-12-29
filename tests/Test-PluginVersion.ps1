# Inspect a built fix without loading the assembly or resolving game dependencies.
using namespace System.Reflection.Metadata
using namespace System.Reflection.PortableExecutable

param(
    [Parameter(Mandatory)] [string] $PluginPath,
    [ValidatePattern('^[0-9]+(\.[0-9]+){1,3}\z')] [string] $Version
)

$ErrorActionPreference = 'Stop'
$file = Get-Item -LiteralPath $PluginPath
$fileVersion = $file.VersionInfo.FileVersion
$stream = $file.OpenRead()
try {
    $pe = [PEReader]::new($stream)
    try {
        if (!$pe.PEHeaders.CorHeader) { return }
        $md = [PEReaderExtensions]::GetMetadataReader($pe)
        $plugin = $false
        $sharedHooks = $false
        foreach ($handle in $md.TypeDefinitions) {
            $type = $md.GetTypeDefinition($handle)
            if ($md.GetString($type.Name) -ceq 'HookChecks' -and $md.GetString($type.Namespace) -ceq 'Ultrawide') {
                foreach ($methodHandle in $type.GetMethods()) {
                    if ($md.GetString($md.GetMethodDefinition($methodHandle).Name) -ceq 'Check') {
                        $sharedHooks = $true
                        break
                    }
                }
            }
            foreach ($item in $type.GetCustomAttributes()) {
                $attribute = $md.GetCustomAttribute($item)
                $ctor = $attribute.Constructor
                if ($ctor.Kind -eq 'MemberReference') {
                    $method = $md.GetMemberReference([MemberReferenceHandle]$ctor)
                    $parent = $method.Parent
                    if ($parent.Kind -eq 'TypeReference') {
                        $owner = $md.GetTypeReference([TypeReferenceHandle]$parent)
                    } elseif ($parent.Kind -eq 'TypeDefinition') {
                        $owner = $md.GetTypeDefinition([TypeDefinitionHandle]$parent)
                    } else { continue }
                } else {
                    $method = $md.GetMethodDefinition([MethodDefinitionHandle]$ctor)
                    $owner = $md.GetTypeDefinition($method.GetDeclaringType())
                }
                if ($md.GetString($owner.Name) -cne 'BepInPlugin' -or
                    $md.GetString($owner.Namespace) -cne 'BepInEx') { continue }
                $plugin = $true

                # BepInPlugin has an instance constructor with three string arguments.
                try {
                    if ($md.GetString($method.Name) -cne '.ctor' -or
                        [BitConverter]::ToString($md.GetBlobBytes($method.Signature)) -ne '20-03-01-0E-0E-0E') {
                        throw 'Unexpected constructor'
                    }
                    $blob = $md.GetBlobReader($attribute.Value)
                    if ($blob.ReadUInt16() -ne 1) { throw 'Invalid attribute header' }
                    $id = $blob.ReadSerializedString()
                    $null = $blob.ReadSerializedString() # Display name
                    $pluginVersion = $blob.ReadSerializedString()
                    if ([string]::IsNullOrWhiteSpace($id) -or $id -match '\p{Cc}' -or $pluginVersion -match '\p{Cc}' -or
                        $blob.ReadUInt16() -ne 0 -or $blob.RemainingBytes) {
                        throw 'Invalid plugin ID or attribute data'
                    }
                } catch {
                    throw "Invalid BepInPlugin in $($file.Name) on $($md.GetString($type.Name)). $($_.Exception.Message)"
                }

                # The compiler often pads FileVersion with a final zero.
                $expected = if ($Version) { $Version } else { $fileVersion }
                $matchesVersion = $pluginVersion -eq $expected -or $pluginVersion -eq "$expected.0" -or
                    (!$Version -and $fileVersion -eq "$pluginVersion.0")
                $summary = "$($file.Name) plugin $id version '$pluginVersion', file '$fileVersion'"
                if (!$matchesVersion -or $pluginVersion -notmatch '^[0-9]+(\.[0-9]+){1,3}\z' -or
                    ($fileVersion -ne $expected -and $fileVersion -ne "$expected.0")) {
                    throw "$summary, expected '$expected'"
                }
                Write-Output $summary
            }
        }
        # A plugin that installs patches must include the checker. Catch a missing
        # build import or an unsupported registration path before copying the DLL.
        if ($plugin -and !$sharedHooks) {
            foreach ($handle in $md.MemberReferences) {
                $member = $md.GetMemberReference($handle)
                if ($member.Parent.Kind -ne 'TypeReference' -or
                    $md.GetString($member.Name) -cnotin 'Patch', 'PatchAll', 'CreateAndPatchAll', 'PatchAllUncategorized') { continue }
                $owner = $md.GetTypeReference([TypeReferenceHandle]$member.Parent)
                if ($md.GetString($owner.Namespace) -ceq 'HarmonyLib' -and
                    $md.GetString($owner.Name) -cin 'Harmony', 'PatchClassProcessor', 'PatchProcessor') {
                    throw "$($file.Name) installs Harmony patches without registration checks. Check the Shared/HookChecks.targets build step or declare the required callbacks explicitly."
                }
            }
        }
    } finally { $pe.Dispose() }
} finally { $stream.Dispose() }
