# Build from source

The tested build uses Windows PowerShell, JDK 21, Android platform 19, Android Build Tools 36.0.0 and **NDK r25c / 25.2.9519653**. The native Android target is ARMv7 API 19. Newer NDKs may no longer support this old Android target; this script intentionally requires the tested NDK.

Install those external prerequisites using the Android SDK tools. For an existing SDK installation, the package names are:

```text
platforms;android-19
build-tools;36.0.0
ndk;25.2.9519653
```

Set `ANDROID_SDK_ROOT` and `JAVA_HOME`, then run from the project folder:

```powershell
./scripts/Build.ps1 -Unsigned
```

If the tools are in separate locations, pass them explicitly:

```powershell
./scripts/Build.ps1 -Unsigned `
  -NdkRoot 'D:/Android/android-ndk-r25c' `
  -BuildToolsRoot 'D:/Android/build-tools/36.0.0' `
  -AndroidJar 'D:/Android/platforms/android-19/android.jar' `
  -JavaHome 'D:/Java/jdk-21'
```

The script runs the five portable host tests, builds the three Android native components, compiles the device-native mocked tests, builds the Java/Dex app and packages an aligned APK. It does not download vendor libraries or connect to a tablet or vehicle. Output goes to ignored `out/`; choose a different `-OutputDirectory` if a prior APK exists.

An unsigned APK cannot be installed normally. For an installable build, create your own Android signing keystore outside the repository, set its password in a process environment variable, and use:

```powershell
./scripts/Build.ps1 `
  -Keystore 'D:/private/mx808-release.p12' `
  -KeyAlias 'release' `
  -StorePasswordEnvironment 'MX808_KEYSTORE_PASSWORD'
```

`MX808_KEYSTORE_PASSWORD` must already be set in that terminal. Do not put passwords, keystores or signing material in commits. A distinct key password can be supplied through `-KeyPasswordEnvironment`.

Your own signing key will differ from the public release's key. Android will not accept an update signed by another key. Export and verify your backups before any required uninstall; private app data is removed by uninstall. The source build does not alter the package identifier to hide this conflict.

## Host tests on Linux/macOS

The header-level tests use ordinary C and can run without Android or vendor software:

```sh
mkdir -p out/tests
for name in date filter uds workflow transfer; do
  cc -std=c11 -O2 -DmainCRTStartup=main "native/${name}_test.c" -o "out/tests/${name}"
  "out/tests/${name}"
done
```

These tests do not contact a vehicle. The Android `query_test`, `backup_test` and `backup_adapter_test` binaries are mocked tests built for the compatible tablet; their test entry points do not run the worker's vehicle workflow. Their backup fixtures create new test directories under `/data/local/tmp`. They are not automatically installed or run by the build script.

## Release signing

The downloadable tested APK is supplied separately as a release asset. Its keystore and password remain private. The app's public signing-certificate SHA-256 is:

```text
789c52fa047f832a080ed6cff575fecbafc5809628fbcd6b1ba804274cad78b0
```

The source and the tested release implement the same application logic. A new build may differ byte-for-byte because packaging timestamps, tool versions and signing affect the APK. Compare the actual release file against its published SHA-256 rather than treating an unsigned rebuild as the release binary.
