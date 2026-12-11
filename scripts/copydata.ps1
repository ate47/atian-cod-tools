param()

$prevPwd = $PWD

try {
    $base = (Get-Item $PSScriptRoot).parent
    Set-Location ($base.Fullname)
    
    Write-Host "-- Copy data"
    if ($IsLinux) {
        # single config generator
        $out = "build/bin"
    } else {
        $out = "build/bin/Release"
    }
    Copy-Item -Recurse "config/data" $out -ErrorAction Ignore > $null
}
finally {
    $prevPwd | Set-Location
}
