param(
    [switch]
    $deployQt
)



$prevPwd = $PWD

try {
    $base = (Get-Item $PSScriptRoot).parent
    Set-Location ($base.Fullname)
    
    scripts/copydata.ps1

    # $IsLinux is only defined in PowerShell 7+, it is $null (false) in Windows PowerShell
    $linux = [bool]$IsLinux
    if ($linux) {
        # single config generator
        $binDir = "build/bin"
        $acts = "build/bin/acts"
        $zip = "build/package/acts-linux.zip"
    } else {
        $binDir = "build/bin/Release"
        $acts = "build/bin/Release/acts.exe"
        $zip = "build/package/acts.zip"
    }

    $base = "build/package/acts"

    # Delete previous builds
    Remove-Item -Recurse -Force -ErrorAction Ignore  "$base" > $null
    Remove-Item -Force -ErrorAction Ignore "$zip" > $null
    Remove-Item -Force -ErrorAction Ignore "$base-dev.zip" > $null
    
    # Create structure
    New-Item "$base" -ItemType Directory > $null
    New-Item "$base/bin" -ItemType Directory > $null
    New-Item "$base/lib" -ItemType Directory > $null

    # api
    if (-not $linux) {
        Copy-Item "$binDir/acts-common.lib" "$base/lib" > $null
        Copy-Item "$binDir/acts-common-ui.lib" "$base/lib" > $null
    }
    Copy-Item -Recurse "include" "$base" > $null
    Copy-Item -Recurse "licenses" "$base" > $null
    Copy-Item -Recurse "examples" "$base" > $null

    # Scans
    Copy-Item "$binDir/data" "$base/bin" -Recurse > $null

    # Info data
    Copy-Item "README.md" "$base/README.md" > $null
    Copy-Item "release/version" "$base/bin/version" > $null

    # Binaries
    if ($linux) {
        Copy-Item "$binDir/*.so" "$base/bin" > $null
        Copy-Item "$binDir/acts" "$base/bin" > $null
    } else {
        Copy-Item "$binDir/*.dll" "$base/bin" > $null
        Copy-Item "$binDir/*.exe" "$base/bin" > $null
    }
    New-Item "$base/bin/package_index" -ItemType Directory > $null

    # Clear test dlls/exes
    Remove-Item -Force -ErrorAction Ignore "$base/bin/test-*.dll" > $null
    Remove-Item -Force -ErrorAction Ignore "$base/bin/test-*.exe" > $null
    Remove-Item -Force -ErrorAction Ignore "$base/bin/test-*.pdb" > $null

    # Clear builder
    Remove-Item -Force -ErrorAction Ignore "$base/bin/abp_*.exe" > $null
    Remove-Item -Force -ErrorAction Ignore "$base/bin/abp_*.pdb" > $null

    # Build exec data

    if ($deployQt) {
        $qtActs = Get-Content "qt_acts.json" | ConvertFrom-Json

        $qtversion = windeployqt --version
        Write-Host "Deploy Qt Version $qtversion"

        $qtActs.executables | ForEach-Object {
            windeployqt @($qtActs.options) "$base/bin/$_"
        }
        $qtActs.delete | ForEach-Object {
            Remove-Item "$base/bin/$_" -Recurse -Force -ErrorAction Ignore
        }
    }

    # Build hashes
    Write-Host "Building hash index directory"
    foreach ($file in (Get-ChildItem config/common_hashes)) {
        $split = $file.Name.LastIndexOf('.')

        if ($split -ne -1) {
            $fileOut = "$base/bin/package_index/$($file.Name.SubString(0, $split)).wni"
        } else {
            $fileOut = "$base/bin/package_index/$($file.Name).wni"
        }

        & $acts --noUpdater -t wni_gen $file.FullName $fileOut
    }
    Write-Host "Building gscbin string index"
    foreach ($file in (Get-ChildItem config/gscbin/opaques)) {
        $split = $file.Name.LastIndexOf('.')

        if ($split -ne -1) {
            $vmName = $file.Name.SubString(0, $split)
        } else {
            $vmName = $file.Name;
        }
        $fileOut = "$base/bin/package_index/gscbin-opaques-$vmName.acef"

        & $acts --noUpdater -t acef_gscopaque $vmName $file.FullName $fileOut opaque zstd_hc
    }

    foreach ($file in (Get-ChildItem config/gscbin/functions)) {
        $split = $file.Name.LastIndexOf('.')

        if ($split -ne -1) {
            $vmName = $file.Name.SubString(0, $split)
        } else {
            $vmName = $file.Name;
        }
        $fileOut = "$base/bin/package_index/gscbin-functions-$vmName.acef"

        & $acts --noUpdater -t acef_gscopaque $vmName $file.FullName $fileOut function zstd_hc
    }
    
    foreach ($file in (Get-ChildItem config/gscbin/methods)) {
        $split = $file.Name.LastIndexOf('.')

        if ($split -ne -1) {
            $vmName = $file.Name.SubString(0, $split)
        } else {
            $vmName = $file.Name;
        }
        $fileOut = "$base/bin/package_index/gscbin-methods-$vmName.acef"

        & $acts --noUpdater -t acef_gscopaque $vmName $file.FullName $fileOut method zstd_hc
    }

    # Compress
    if ($linux) {
        # zip keeps the unix permissions (the executable bit), Compress-Archive doesn't
        $zipFull = Join-Path $PWD $zip
        Push-Location (Split-Path $base -Parent)
        try {
            zip -r -q -y $zipFull (Split-Path $base -Leaf)
            if ($LASTEXITCODE -ne 0) {
                throw "zip failed with $LASTEXITCODE"
            }
        }
        finally {
            Pop-Location
        }
        Write-Host "Packaged to '$zip'"
        return
    }
    Compress-Archive -LiteralPath "$base" -DestinationPath "$zip" > $null
    Write-Host "Packaged to '$zip'"

    Write-Host "Building dev package..."
    foreach ($fileItem in (Get-ChildItem $base/bin)) {
        $fileName = $fileItem.Name
        $split = $fileName.LastIndexOf(".exe")

        if ($split -ne -1) {
            $pdbFile = "build/bin/$($fileName.SubString(0, $split)).pdb"
        }
        else {
            $split = $fileName.LastIndexOf(".dll")

            if ($split -ne -1) {
                $pdbFile = "build/bin/$($fileName.SubString(0, $split)).pdb"
            }
            else {
                continue
            }
        }
        Copy-Item $pdbFile "$base/bin" -ErrorAction Ignore
    }
    Compress-Archive -LiteralPath "$base" -DestinationPath "$base-dev.zip" > $null
    Write-Host "Packaged to '$base-dev.zip'"

}
finally {
    $prevPwd | Set-Location
}