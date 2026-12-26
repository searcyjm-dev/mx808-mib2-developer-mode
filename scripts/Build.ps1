[CmdletBinding()]
param(
    [string]$SdkRoot = $env:ANDROID_SDK_ROOT,
    [string]$NdkRoot = $env:ANDROID_NDK_HOME,
    [string]$BuildToolsRoot,
    [string]$AndroidJar,
    [string]$JavaHome = $env:JAVA_HOME,
    [string]$OutputDirectory,
    [switch]$Unsigned,
    [string]$Keystore,
    [string]$KeyAlias = 'release',
    [string]$StorePasswordEnvironment = 'MX808_KEYSTORE_PASSWORD',
    [string]$KeyPasswordEnvironment
)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
if(!$SdkRoot){$SdkRoot=$env:ANDROID_HOME}
if(!$NdkRoot -and $SdkRoot){$NdkRoot=Join-Path $SdkRoot 'ndk\25.2.9519653'}
if(!$BuildToolsRoot -and $SdkRoot){$BuildToolsRoot=Join-Path $SdkRoot 'build-tools\36.0.0'}
if(!$AndroidJar -and $SdkRoot){$AndroidJar=Join-Path $SdkRoot 'platforms\android-19\android.jar'}
if(!$OutputDirectory){$OutputDirectory=Join-Path $repo 'out'}
if(!$JavaHome){$javac=Get-Command javac -ErrorAction Stop;$JavaHome=Split-Path -Parent (Split-Path -Parent $javac.Source)}
if(!$NdkRoot -or !$BuildToolsRoot -or !$AndroidJar){throw 'Set Android SDK/NDK locations or pass the explicit paths described in docs/BUILDING.md.'}
$ndk=Join-Path $NdkRoot 'toolchains\llvm\prebuilt\windows-x86_64'
$clang=Join-Path $ndk 'bin\clang.exe'
$link=Join-Path $ndk 'bin\ld.lld.exe'
$tools=$BuildToolsRoot
foreach($path in @($clang,$link,$AndroidJar,(Join-Path $JavaHome 'bin\javac.exe'),(Join-Path $tools 'aapt.exe'),(Join-Path $tools 'd8.bat'),(Join-Path $tools 'zipalign.exe'),(Join-Path $tools 'apksigner.bat'))){if(!(Test-Path -LiteralPath $path)){throw "Missing required tool: $path"}}
if((Get-Content -LiteralPath (Join-Path $NdkRoot 'source.properties') -Raw) -notmatch 'Pkg.Revision\s*=\s*25\.2\.9519653'){throw 'Use the tested NDK r25c (25.2.9519653), which supports Android API 19.'}
if(!$Unsigned -and (!$Keystore -or !(Test-Path -LiteralPath $Keystore))){throw 'Choose -Unsigned, or pass your own private -Keystore. No key is supplied by this project.'}
if(!$Unsigned -and ![Environment]::GetEnvironmentVariable($StorePasswordEnvironment)){throw 'Set the named keystore-password environment variable without putting the password in source files.'}
if(!$Unsigned -and $KeyPasswordEnvironment -and ![Environment]::GetEnvironmentVariable($KeyPasswordEnvironment)){throw 'The selected key-password environment variable is empty.'}
[xml]$manifest=Get-Content -LiteralPath (Join-Path $repo 'app\source\AndroidManifest.xml') -Raw
$version=$manifest.manifest.GetAttribute('versionName','http://schemas.android.com/apk/res/android')
$outputName='MX808-5F-Developer-'+$version+$(if($Unsigned){'-unsigned'}else{''})+'.apk'
$OutputDirectory=[IO.Path]::GetFullPath($OutputDirectory)
$apk=Join-Path $OutputDirectory $outputName
if(Test-Path -LiteralPath $apk){throw 'The output APK already exists. Choose a new output directory to preserve it.'}
foreach($name in @('classes','dex','stage\lib\armeabi-v7a','tests')){New-Item -ItemType Directory -Path (Join-Path $OutputDirectory $name) -Force|Out-Null}
function Check-NativeExit([string]$step){if($LASTEXITCODE -ne 0){throw "$step failed ($LASTEXITCODE)"}}
$priorJavaHome=$env:JAVA_HOME
Push-Location $repo
try {
    $env:JAVA_HOME=$JavaHome
    foreach($test in @('date_test','filter_test','uds_test','workflow_test','transfer_test')){
        $obj=Join-Path $OutputDirectory "tests\$test.obj"
        $exe=Join-Path $OutputDirectory "tests\$test.exe"
        & $clang --target=x86_64-pc-windows-msvc -O2 -ffreestanding -fno-stack-protector -c "native/$test.c" -o $obj
        Check-NativeExit "$test compile"
        & $link -flavor link /entry:mainCRTStartup /subsystem:console /nodefaultlib "/out:$exe" $obj
        Check-NativeExit "$test link"
        & $exe
        Check-NativeExit "$test execution"
        Write-Output "$test passed"
    }
    $common=@('--target=armv7a-linux-androideabi19',"--sysroot=$ndk\sysroot",'-mthumb','-O2','-Wall','-Wextra','-Werror','-fstack-protector-strong')
    $lib=Join-Path $OutputDirectory 'stage\lib\armeabi-v7a'
    & $clang @common -fPIC -shared -D_FORTIFY_SOURCE=2 '-Wl,-z,relro,-z,now,-z,noexecstack' '-Wl,--no-undefined' -o "$lib\libdt30bridge.so" native/launcher.c
    Check-NativeExit 'Native launcher'
    & $clang @common -fPIE -pie '-Wl,--export-dynamic,-z,relro,-z,now,-z,noexecstack' -o "$lib\libdt30worker.so" native/worker.c native/helper_adapter.c -ldl
    Check-NativeExit 'Native helper'
    & $clang --target=armv7a-linux-androideabi19 "--sysroot=$ndk\sysroot" -mthumb -fPIC -shared -O0 -Wall -Wextra -Werror '-Wl,-z,relro,-z,now,-z,noexecstack' '-Wl,--no-undefined' -o "$lib\libdt30control.so" native/control.c
    Check-NativeExit 'Native control'
    foreach($test in @('query_test','backup_test')){
        & $clang @common -fPIE -pie '-Wl,-z,relro,-z,now,-z,noexecstack' -o (Join-Path $OutputDirectory "tests\$test") "native/$test.c" -ldl
        Check-NativeExit "$test ARM compilation"
    }
    & $clang @common -fPIE -pie -DMX_REAL_ADAPTER '-Wl,--export-dynamic,-z,relro,-z,now,-z,noexecstack' -o (Join-Path $OutputDirectory 'tests\backup_adapter_test') native/backup_test.c native/helper_adapter.c -ldl
    Check-NativeExit 'Backup-adapter integration compilation'
    $java=@(Get-ChildItem -LiteralPath 'app\source' -Filter '*.java'|Sort-Object Name|ForEach-Object {$_.FullName})
    & "$JavaHome\bin\javac.exe" -g:source,lines -encoding UTF-8 -source 8 -target 8 -Xlint:-options -bootclasspath $AndroidJar -d (Join-Path $OutputDirectory 'classes') @java
    Check-NativeExit 'Java compilation'
    & "$JavaHome\bin\jar.exe" cf (Join-Path $OutputDirectory 'classes.jar') -C (Join-Path $OutputDirectory 'classes') .
    Check-NativeExit 'Class archive'
    & "$tools\d8.bat" --min-api 19 --lib $AndroidJar --output (Join-Path $OutputDirectory 'dex') (Join-Path $OutputDirectory 'classes.jar')
    Check-NativeExit 'Dex compilation'
    $raw=Join-Path $OutputDirectory 'unsigned.apk'
    & "$tools\aapt.exe" package -f -M app/source/AndroidManifest.xml -S app/source/res -I $AndroidJar -F $raw
    Check-NativeExit 'Resources'
    Push-Location (Join-Path $OutputDirectory 'dex')
    try{& "$tools\aapt.exe" add $raw classes.dex;Check-NativeExit 'Dex packaging'}finally{Pop-Location}
    Push-Location (Join-Path $OutputDirectory 'stage')
    try{& "$tools\aapt.exe" add $raw lib/armeabi-v7a/libdt30bridge.so lib/armeabi-v7a/libdt30worker.so lib/armeabi-v7a/libdt30control.so;Check-NativeExit 'Native packaging'}finally{Pop-Location}
    if($Unsigned){& "$tools\zipalign.exe" -f 4 $raw $apk;Check-NativeExit 'Unsigned alignment'}
    else {
        $aligned=Join-Path $OutputDirectory 'aligned.apk'
        & "$tools\zipalign.exe" -f 4 $raw $aligned
        Check-NativeExit 'Alignment'
        $sign=@('sign','--ks',$Keystore,'--ks-key-alias',$KeyAlias,'--ks-pass',"env:$StorePasswordEnvironment",'--min-sdk-version','19','--v1-signing-enabled','true','--v2-signing-enabled','true','--v3-signing-enabled','false','--v4-signing-enabled','false','--out',$apk)
        if($KeyPasswordEnvironment){$sign+=@('--key-pass',"env:$KeyPasswordEnvironment")}
        $sign+=$aligned
        & "$tools\apksigner.bat" @sign
        Check-NativeExit 'Signing'
        & "$tools\apksigner.bat" verify --verbose --min-sdk-version 19 $apk
        Check-NativeExit 'Signature verification'
    }
    & "$tools\zipalign.exe" -c 4 $apk
    Check-NativeExit 'Final alignment'
    Get-FileHash -Algorithm SHA256 -LiteralPath $apk
} finally { $env:JAVA_HOME=$priorJavaHome;Pop-Location }
