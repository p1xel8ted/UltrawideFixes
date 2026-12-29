#pragma once

// Define verified Target objects here. Include data producers in the same scan.
// For wrapped builds, arrange for Start's scan to run after unpacking.
static const std::initializer_list<Target*> Targets = {};

// Supply a typed hook and persistent original pointer. Verify any additional
// data or layout requirements before enabling a dependent entry.
template<class Fn>
static bool InstallEntry(const char* name, const Target& entry, Fn hook, Fn* original,
                         const Target& data, bool layoutVerified)
{
    return InstallFeature(name, {
        Require(data), Require("layout", layoutVerified), Detour(entry, hook, original)
    });
}

static void InstallGameFeatures()
{
    // Call InstallEntry or InstallFeature per independent group. Use View::Update
    // in verified layout callbacks and check mapping validity before writing.
    // For a known direct call, include Require("expected call", CallsTarget(caller, offset, callee)).
    // The offset starts at the four-byte operand after E8. Scan both targets independently.
}
