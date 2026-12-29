# After configuring a desktop build, run in the same Qt / MinGW environment.
# -Desktop briefly shows test windows. No system clipboard or network content.
param([string]$BuildDirectory='build/desktop',
      [string]$Browser="${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe",
      [switch]$Desktop)
$ErrorActionPreference='Stop'
$build=(Resolve-Path $BuildDirectory).Path
$folder=Join-Path $build 'scroll-pages'
New-Item -ItemType Directory -Force -Path $folder | Out-Null
$page=([uri](Join-Path $PSScriptRoot 'scroll-page.html')).AbsoluteUri
$targets=@('scroll_content_tests')
if($Desktop){$targets+='scroll_live_tests'}
cmake --build $build --target @targets
if($LASTEXITCODE){throw 'Test build failed'}
foreach($scene in 0,1,2,3){
    foreach($mode in 'doc','film'){
        $png="$folder\$mode$scene.png"
        $url=$page+'?scene='+$scene+'&'+$mode
        $p=Start-Process -WindowStyle Hidden -FilePath $Browser -Wait -PassThru -ArgumentList @(
            '--headless=new','--no-first-run','--no-default-browser-check','--disable-extensions',
            '--disable-background-networking','--disable-sync','--hide-scrollbars',
            '--window-size=806,12672','--force-device-scale-factor=1',
            ('--user-data-dir="'+$folder+'\renderer"'),('--screenshot="'+$png+'"'),$url)
        if($p.ExitCode -or !(Test-Path -LiteralPath $png)){throw "Unable to render $url"}
    }
}
& "$build\tests\scroll_content_tests.exe" $folder
if($LASTEXITCODE){throw 'Content replay failed'}
if($Desktop){
    $p=Start-Process -FilePath "$build\tests\scroll_live_tests.exe" -WindowStyle Hidden -Wait -PassThru -ArgumentList ('"'+$folder+'"')
    Get-Content "$folder\live-results.txt"
    if($p.ExitCode){throw 'Desktop scrolling test failed'}
    $p=Start-Process -FilePath "$build\tests\scroll_live_tests.exe" -WindowStyle Hidden -Wait -PassThru -ArgumentList ('"'+$folder+'" --pins')
    Get-Content "$folder\pin-results.txt"
    if($p.ExitCode){throw 'Long pin test failed'}
}
