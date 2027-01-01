. "$PSScriptRoot/Compare-Picture.ps1"

# Compare recorded observations, independent of the isolated callback result.
function Compare-Playback($Info, [string]$Evidence, [string]$Build) {
    if ($Build -cnotmatch '\A[a-f0-9]{64}\+[a-f0-9]{64}\z') { throw 'Invalid game+fix SHA-256 pair' }
    $file = Get-Item -LiteralPath $Evidence
    $record = Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json -AsHashtable -DateKind String
    if ($record -isnot [Collections.IDictionary] -or $record.game -isnot [string] -or
        $record.sourceSha256 -isnot [string] -or $record.build -isnot [string] -or
        $record.game -cne $Info.game -or $record.sourceSha256 -cne $Info.sourceSha256 -or $record.build -cne $Build -or
        $record.owner -isnot [string] -or [string]::IsNullOrWhiteSpace($record.owner)) {
        throw 'Game, source hash, build or full-screen owner is missing or stale'
    }
    $cases = @('matching','width','height','fixed')
    if ($Info.status -eq 'picture') { $cases = @('picture') }
    if ($record.observations -isnot [array] -or $record.observations.Count -ne $cases.Count) {
        throw 'Expected one observation per playback case'
    }
    "Playback owner: $($record.owner)"
    foreach ($case in $cases) {
        $matchesForCase = @($record.observations | Where-Object case -CEQ $case)
        if ($matchesForCase.Count -ne 1) { throw "Missing or ambiguous playback observation for $case" }
        $row = $matchesForCase[0]
        if ($row.case -isnot [string] -or $row.player -isnot [string] -or [string]::IsNullOrWhiteSpace($row.player)) {
            throw "Invalid case or player for $case"
        }
        if ($case -eq 'fixed' -and ($record.observations | Where-Object case -CNE fixed).player -ccontains $row.player) {
            throw 'Supply a separate fixed-size player for the control'
        }
        if ($Info.game -eq 'Constance' -and (($case -eq 'fixed') -ne ($row.player -ceq 'video_Desc'))) {
            throw 'Constance must use video_Desc only for its fixed-size control'
        }
        if ($row.proof -isnot [string] -or [string]::IsNullOrWhiteSpace($row.proof) -or
            [IO.Path]::IsPathRooted($row.proof) -or $row.proof -match '(^|[\\/])\.\.([\\/]|$)|:') {
            throw "Expected a capture path relative to the observations for $case"
        }
        $capture = Get-Item -LiteralPath (Join-Path $file.DirectoryName $row.proof)
        if ($capture.PSIsContainer -or !$capture.Length -or $capture.FullName -eq $file.FullName -or
            ($capture.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw "No independent capture for $case"
        }
        for ($item = $capture.Directory; $item.FullName -ne $file.DirectoryName; $item = $item.Parent) {
            if (!$item -or ($item.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
                throw "Invalid capture path for $case"
            }
        }
        if ($row.proportional -isnot [bool] -or $row.returned -isnot [bool]) {
            throw "Missing frame shape or return-to-play evidence for $case"
        }
        if ($case -ne 'fixed') { Compare-Picture $row.picture $case }
        if ($case -eq 'picture') {
            $status = if ($row.proportional -and $row.returned) { 'PASS' } else { 'FAIL' }
            "$status playback $($row.player) proportional=$($row.proportional) returned=$($row.returned)"
            continue
        }
        foreach ($field in 'requested','before','first','last') {
            $pair = $row[$field]
            if ($pair -isnot [array] -or $pair.Count -ne 2) { throw "$case requires [width,height] in $field" }
            foreach ($value in $pair) {
                if (($value -isnot [long] -and $value -isnot [int]) -or $value -le 0) {
                    throw "Invalid $field dimensions for $case"
                }
            }
        }
        $request = $row.requested -join 'x'
        $before = $row.before -join 'x'
        $validInput = switch ($case) {
            'matching' { $before -eq $request }
            'width'    { $row.before[0] -ne $row.requested[0] -and $row.before[1] -eq $row.requested[1] }
            'height'   { $before -eq '1920x1080' -and $request -eq '1920x1200' }
            'fixed'    { $before -ne $request }
        }
        if (!$validInput) { throw "Wrong starting or requested dimensions for $case" }

        $expected = if ($case -eq 'fixed') { $before } else { $request }
        $first = $row.first -join 'x'
        $last = $row.last -join 'x'
        $status = if ($first -eq $expected -and $last -eq $expected -and $row.proportional -and $row.returned) {
            'PASS'
        } else { 'FAIL' }
        "$status $case $($row.player) expected=$expected first=$first last=$last proportional=$($row.proportional) returned=$($row.returned)"
    }
}
