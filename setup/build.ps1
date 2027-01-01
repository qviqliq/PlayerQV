param([Parameter(Mandatory=$true)][string]$Payload,[Parameter(Mandatory=$true)][string]$BuildDir,[switch]$Test,[switch]$Reuse,[switch]$Online)
$ErrorActionPreference='Stop'
$Payload=(Resolve-Path $Payload).Path
$BuildDir=(New-Item -Type Directory -Path $BuildDir -Force).FullName
if(!(Get-Command cl.exe -ErrorAction SilentlyContinue)){throw 'Use the Visual Studio x64 Native Tools shell'}
$src=$PSScriptRoot
$files=@('PlayerQV.exe','PlayerQV.ico','vcruntime140.dll','vcruntime140_1.dll','msvcp140.dll','README.md')
if($Online){
    $files+='NOTICE.txt'
}else{
foreach($dir in 'codecs','licenses'){
    $files+=@(Get-ChildItem "$Payload\$dir" -File | Sort-Object Name | ForEach-Object { "$dir\$($_.Name)" })
}
if($files.Count -ne 25){throw 'Expected 25 payload files'}
}
if(Test-Path "$Payload\wallpapers"){
    $files+=@(Get-ChildItem "$Payload\wallpapers" -File -Filter '*.jpg' | Where-Object Name -Match '^\d\d\.jpg$' | Sort-Object Name | ForEach-Object {"wallpapers\$($_.Name)"})
}
Set-Location $BuildDir
Copy-Item "$Payload\PlayerQV.ico" app.ico -Force
Copy-Item "$src\..\portal.jpg" portal.jpg -Force
Copy-Item "$src\install.rc" . -Force
$opts=@('/nologo','/O1','/EHsc','/std:c++17','/utf-8','/MT','/W3',"/I$BuildDir")
if($Online){$opts+='/DQV_ONLINE'}
if($Test){$opts+='/DQV_TEST'}
$libs=@('user32.lib','advapi32.lib','gdi32.lib','gdiplus.lib','shell32.lib','ole32.lib','uuid.lib','comctl32.lib','dwmapi.lib','cabinet.lib','bcrypt.lib','uxtheme.lib')
$names=$files | ForEach-Object {'L"'+$_.Replace('\','\\')+'",'}
[IO.File]::WriteAllLines("$BuildDir\names.h",[string[]]$names)
& rc /nologo /dREMOVE_APP /fo remove.res install.rc
if($LASTEXITCODE){throw 'uninstall resources'}
& cl @opts /DREMOVE_APP /FeUninstall.exe "$src\setup.cpp" remove.res @libs /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT
if($LASTEXITCODE){throw 'uninstaller'}
& cl /nologo /O2 /EHsc /std:c++17 /MT /Fepack.exe "$src\pack.cpp" cabinet.lib
if($LASTEXITCODE){throw 'packer'}
$i=100
$entries=@()
$res=@()
foreach($rel in $files+@('Uninstall.exe')){
    if($rel -eq 'Uninstall.exe'){$path="$BuildDir\$rel"}else{$path="$Payload\$rel"}
    $sha=(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash
    $compressed="p-$sha.bin"
    if(!$Reuse -or !(Test-Path $compressed)){
        & .\pack.exe $path $compressed
        if($LASTEXITCODE){throw "pack $rel"}
    }
    $entries+='{' + $i + ',' + (Get-Item -LiteralPath $path).Length + ', "' + $sha + '"},'
    $res+="$i RCDATA ""$compressed"""
    $i++
}
[IO.File]::WriteAllLines("$BuildDir\files.h",[string[]]$entries)
[IO.File]::WriteAllLines("$BuildDir\files.rc",[string[]]$res)
& rc /nologo /fo setup.res install.rc
if($LASTEXITCODE){throw 'setup resources'}
& cl @opts /FePlayerQV-Setup-x64.exe "$src\setup.cpp" setup.res @libs /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT
if($LASTEXITCODE){throw 'installer'}
Get-Item PlayerQV-Setup-x64.exe | Format-List Name,Length
