# Measure the movie itself. A correctly sized render texture can contain a cropped picture.
function Assert-PictureRect($Rect, $Name) {
    if ($Rect -isnot [array] -or $Rect.Count -ne 4) { throw "Missing [x,y,width,height] for $Name" }
    foreach ($value in $Rect) {
        if (($value -isnot [int] -and $value -isnot [long] -and $value -isnot [double]) -or
            ![double]::IsFinite($value) -or [math]::Abs([double]$value) -gt [int]::MaxValue) {
            throw "Invalid pixel coordinate for $Name"
        }
    }
    if ($Rect[2] -lt 1 -or $Rect[3] -lt 1) { throw "Invalid dimensions for $Name" }
}

function Compare-Picture($Picture, [string]$Case) {
    if ($Picture -isnot [Collections.IDictionary] -or
        $Picture.source -isnot [array] -or $Picture.source.Count -ne 2 -or
        $Picture.transition -isnot [array] -or $Picture.transition.Count -ne 2 -or
        $Picture.frames -isnot [array] -or $Picture.frames.Count -lt 3) {
        throw "Missing movie dimensions or transition frames for $Case"
    }
    foreach ($n in $Picture.source + $Picture.transition) {
        if (($n -isnot [long] -and $n -isnot [int]) -or $n -lt 0 -or $n -gt [int]::MaxValue) {
            throw "Invalid source size or frame number for $Case"
        }
    }
    $width, $height = $Picture.source
    $start, $end = $Picture.transition
    if (!$width -or !$height -or $end - $start -lt 2) { throw "Invalid movie size or transition for $Case" }

    $previous = -1
    $count = 0
    $failure = $null
    foreach ($frame in $Picture.frames) {
        $index = $frame.index
        if ($frame -isnot [Collections.IDictionary] -or ($index -isnot [long] -and $index -isnot [int]) -or
            $index -le $previous) { throw "Expected ordered frame numbers for $Case" }
        $previous = $index
        if ($index -ge $start -and $index -le $end) { $count++ }
        foreach ($field in 'viewport','sampled','drawn','clip') {
            Assert-PictureRect $frame[$field] "$Case frame $index $field"
        }
        $view = $frame.viewport
        $draw = $frame.drawn
        $clip = $frame.clip
        $sample = $frame.sampled
        # Integral width ratios must not round the height ratio to an integer.
        $scale = [math]::Min([double]$view[2] / $width, [double]$view[3] / $height)
        foreach ($axis in 0,1) {
            $size = $axis + 2
            $extent = $Picture.source[$axis] * $scale
            $near = $view[$axis] + ($view[$size] - $extent) / 2
            $far = $near + $extent
            $drawEnd = $draw[$axis] + $draw[$size]
            $reason = if ([math]::Abs($sample[$axis]) -gt 0.001 -or
                [math]::Abs($sample[$axis] + $sample[$size] - $Picture.source[$axis]) -gt 0.001) {
                "source cropped to [$($sample -join ',')] from ${width}x$height"
            } elseif ([math]::Abs($draw[$axis] - $near) -gt 1 -or [math]::Abs($drawEnd - $far) -gt 1) {
                "expected edges $near..$far, drew $($draw[$axis])..$drawEnd"
            } elseif ($clip[$axis] -gt $draw[$axis] + 1 -or $clip[$axis] + $clip[$size] -lt $drawEnd - 1) {
                "clipped by [$($clip -join ',')]"
            }
            if ($reason -and !$failure) { $failure = "frame $index $('xy'[$axis]) $reason" }
        }
    }
    if ($count -ne $end - $start + 1) { throw "Incomplete transition $start..$end for $Case" }
    if ($failure) { return "FAIL picture $Case $failure" }
    "PASS picture $Case $($Picture.frames.Count) frames, transition $start..$end"
}
