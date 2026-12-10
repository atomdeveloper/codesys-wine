Wine / .NET culture enumeration failure: local diagnostic material

STATUS AND SCOPE
The fuller original probe was executed with genuine Windows x86 .NET 8.0.14
under WineADV 11.20, source revision 66caeb4, on KDE neon (Ubuntu noble).
ICU mode failed and NLS mode passed. The reduced dependency-free source in
this directory preserves the same four framework calls; this reduced source
and portable SDK build recipe have been prepared but not rerun.

No proprietary assemblies, compiled binaries, application projects, usernames,
absolute personal paths, license data, account data or credentials are included.
The test does not contact a PLC or download/install application packages.

UPSTREAM POLICY
This source was generated with AI assistance for local diagnosis. It is NOT an
upstream Wine patch or test contribution. Wine maintainers do not accept
LLM-generated source. Do not present it as independently human-authored or
assume that review/testing removes that restriction. The preferred initial
upstream contribution is the concise observed-results report, with AI assistance
disclosed. Follow current maintainer guidance before attaching generated code.

BUILD (a host .NET 8 SDK is required; Microsoft runtime not redistributed here)
Copy CultureProbe.cs.txt to CultureProbe.cs and CultureProbe.csproj.txt to
CultureProbe.csproj in a scratch directory. Then run:

  dotnet build CultureProbe.csproj -c Release -r win-x86 --self-contained false -o out

This produces a managed DLL; the Windows x86 dotnet host is selected explicitly
below. Install a genuine Microsoft x86 .NET 8.0.14 runtime in a disposable Wine
prefix before testing. No runtime or prefix installer command is included here.
Use a separate diagnostic prefix, not an active application session.

RUN (POSIX shell; choose your prepared prefix and probe directory)
Set PROBE_PREFIX to the absolute Unix path of that disposable prefix. Set
PROBE_DLL_WIN to the Windows path of out/CultureProbe.dll (for example, a
Z:\path\to\probe\out\CultureProbe.dll path). Set WINE_BIN to the intended
Wine executable. These variables are intentionally unspecified.

  env -u LD_PRELOAD WINEPREFIX="$PROBE_PREFIX" WINEARCH=win64 \
    DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=0 DOTNET_SYSTEM_GLOBALIZATION_USENLS=0 \
    "$WINE_BIN" 'C:\Program Files (x86)\dotnet\dotnet.exe' \
    "$PROBE_DLL_WIN" > icu.log 2>&1

  env -u LD_PRELOAD WINEPREFIX="$PROBE_PREFIX" WINEARCH=win64 \
    DOTNET_SYSTEM_GLOBALIZATION_INVARIANT=0 DOTNET_SYSTEM_GLOBALIZATION_USENLS=1 \
    "$WINE_BIN" 'C:\Program Files (x86)\dotnet\dotnet.exe' \
    "$PROBE_DLL_WIN" > nls.log 2>&1

Use a Windows path for the managed DLL argument; dotnet receives that argument
without any shell path translation.
Capture the exit status immediately after each command. Exit0=allpass,
exit1=one or more framework calls failed, exit2=wrong runtime or architecture.
The runtime configuration disables patch roll-forward, so a missing exact
runtime produces a host error instead of silently testing another version.

EXPECTED OBSERVATION ON THE REPORTED CONFIGURATION
Direct GetCultureInfo("de") succeeds in both modes. ICU enumeration fails on
"bgc", which also makes CultureInfoConverter fail before it reaches normal
German-name conversion. With NLS, enumeration returned987 cultures and the
converter returned "de". The count is environment/version specific, not a
universal acceptance criterion. On native Windows or corrected Wine both
modes should complete without these exceptions.

WORKAROUND
Set DOTNET_SYSTEM_GLOBALIZATION_USENLS=1 only for the affected Windows .NET
application launcher. This selects documented NLS globalization APIs; it does
not remove culture data as invariant mode would. It is a workaround, not an
upstream Wine source fix. Do not apply it globally without testing other apps.
