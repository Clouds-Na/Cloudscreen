# Optional Windows integration check. Uses the local page and a unique Edge profile.
# Run with the same Qt and MinGW PATH as the development build.
param([string]$BuildDirectory="build/smart")
$ErrorActionPreference="Stop"
$build=(Resolve-Path $BuildDirectory).Path
$exe=Join-Path $build 'tests\smart_tests.exe'
$profile=Join-Path $build ("region-edge-"+[guid]::NewGuid())
$url=([uri](Join-Path $PSScriptRoot "page.html")).AbsoluteUri
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class RegionFixture {
  public delegate bool Visitor(IntPtr h, IntPtr unused);
  [DllImport("user32.dll")] static extern bool EnumWindows(Visitor visit, IntPtr data);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h,out uint pid);
  [DllImport("user32.dll",CharSet=CharSet.Unicode)] static extern int GetClassName(IntPtr h,System.Text.StringBuilder s,int n);
  [DllImport("user32.dll")] static extern bool ShowWindowAsync(IntPtr h,int command);
  [DllImport("user32.dll")] static extern bool PostMessage(IntPtr h,uint m,IntPtr w,IntPtr l);
  public static bool ShowFixture(uint target, bool close) {
    bool found=false;
    EnumWindows((h,data)=>{
      uint pid; GetWindowThreadProcessId(h,out pid);
      if(pid!=target)return true;
      var name=new System.Text.StringBuilder(128);
      GetClassName(h,name,128);
      if(name.ToString()!="Chrome_WidgetWin_1")return true;
      if(close)PostMessage(h,16,IntPtr.Zero,IntPtr.Zero);
      else ShowWindowAsync(h,4);
      found=true;
      return true;
    },IntPtr.Zero);
    return found;
  }
}
"@
$edge=Join-Path ([Environment]::GetFolderPath("ProgramFilesX86")) 'Microsoft\Edge\Application\msedge.exe'
$instance=Start-Process $edge -WindowStyle Hidden -PassThru -ArgumentList @(
    ('--user-data-dir="'+$profile+'"'),"--app=$url","--no-first-run","--no-default-browser-check",
    "--disable-background-networking","--disable-sync","--disable-extensions",
    "--force-device-scale-factor=1","--window-size=900,600")
try{
    for($i=0;$i -lt 30;$i++){
        Start-Sleep -Milliseconds 250
        if($instance.HasExited){throw 'Fixture process exited'}
        if([RegionFixture]::ShowFixture($instance.Id,$false)){break}
    }
    Start-Sleep -Milliseconds 850
    $log=Join-Path $build 'fixture.log'
    $errors=Join-Path $build 'fixture-errors.log'
    $test=Start-Process $exe -WindowStyle Hidden -PassThru -Wait -ArgumentList @('--fixture',$instance.Id) -RedirectStandardOutput $log -RedirectStandardError $errors
    Get-Content $log,$errors
    Get-Content (Join-Path $build 'fixture-detail.txt') -Tail 6
    if($test.ExitCode){throw "Edge check failed ($($test.ExitCode))"}
}finally{
    if(!$instance.HasExited){[void][RegionFixture]::ShowFixture($instance.Id,$true)}
}
