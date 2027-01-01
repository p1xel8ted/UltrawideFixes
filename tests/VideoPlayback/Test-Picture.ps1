. "$PSScriptRoot/Compare-Picture.ps1"

function Test-MoviePicture([string]$Name, [string]$Expected, [scriptblock]$Change) {
    $picture = @{
        source = 1920,1080
        transition = 20,22
        frames = @(foreach ($i in 0,20,21,22,80) {
            @{ index=$i; viewport=0,0,3440,1440; sampled=0,0,1920,1080; drawn=440,0,2560,1440; clip=0,0,3440,1440 }
        })
    }
    & $Change $picture $picture.frames[2]
    try {
        $result = Compare-Picture $picture $Name
    } catch {
        if ($Expected -ne 'UNVERIFIED') { throw }
        $result = "UNVERIFIED $($_.Exception.Message)"
    }
    if ($result -notlike "$Expected *") { throw "Expected $Expected for $Name, got $result" }
    "PASS picture detector $Name ($result)"
}

Test-MoviePicture fit PASS {}
Test-MoviePicture resize PASS {
    param($p,$f)
    $f.viewport = 100,20,1920,1200
    $f.clip = $f.viewport
    $f.drawn = 100,80,1920,1080
}
Test-MoviePicture rounding PASS { param($p,$f) $f.drawn = 440.5,0,2559,1440 }
Test-MoviePicture downscale PASS {
    param($p,$f)
    $f.viewport = 0,0,1920,960
    $f.clip = $f.viewport
    $f.drawn = 107,0,1706,960
}
Test-MoviePicture undersize FAIL {
    param($p,$f)
    $f.viewport = 0,0,3840,1440
    $f.clip = $f.viewport
    $f.drawn = 960,180,1920,1080
}
Test-MoviePicture zoom FAIL { param($p,$f) $f.drawn = 120,-180,3200,1800 }
Test-MoviePicture source FAIL { param($p,$f) $f.sampled = 0,108,1920,864 }
Test-MoviePicture mask FAIL { param($p,$f) $f.clip = 0,16,3440,1424 }
Test-MoviePicture shrink FAIL { param($p,$f) $f.drawn = 760,180,1920,1080 }
Test-MoviePicture stretch FAIL { param($p,$f) $f.drawn = 0,0,3440,1440 }
Test-MoviePicture first FAIL { param($p) $p.frames[0].drawn[0] = 441.1 }
Test-MoviePicture last FAIL { param($p) $p.frames[-1].clip[2] = 2560 }
Test-MoviePicture gap UNVERIFIED { param($p) $p.frames = $p.frames[0,1,3,4] }
Test-MoviePicture duplicate UNVERIFIED { param($p,$f) $f.index = 20 }
Test-MoviePicture missing UNVERIFIED { param($p,$f) $f.Remove('sampled') }
Test-MoviePicture invalid UNVERIFIED { param($p,$f) $f.drawn[1] = [double]::NaN }
