CODESYS SP22 Patch 6 on Wine — EXPERIMENTAL

Status: observed working on one Linux/KDE installation using a dedicated
Wine-ADV 11.20 runtime (source snapshot 66caeb4). This is a troubleshooting
reference, not an official CODESYS Linux port or a complete installer recipe.
The IDE is the Windows 64-bit CODESYS 3.5.22.60 build. Native .NET Framework
4.8 is installed in the prefix. The separate graphical Installer uses x86
.NET 8.0.14. Official licensed CODESYS packages and tools were used.

CONTENTS
shell32/       Shortcut-installation failure, exact local patch and evidence.
display/       Stale XRandR geometry, exact local patch and isolated tests.
globalization/ .NET culture enumeration failure and documented NLS workaround.
launcher-notes.txt  Unique logs, manual MCP startup and local Codex connection.

OBSERVED RESULTS
- shell32 shortcut removal: original 25 failures/133 checks; patched 0/133.
- Display refresh: rebuilt baseline 12 failures/21 checks; patched 0/21.
- .NET culture handling: default ICU reproduces the invalid de dictionary-key
  error caused by bgc enumeration; NLS passes all five diagnostic checks.
- Second IDE launch: a shared cmd.exe output file caused Sharing violation
  before the IDE started. A unique log per launch allowed two IDE processes.
- CODESYS only supports one enabled MCP server at a time. Normal startup now
  leaves MCP disabled; enable it manually in the desired IDE window.

LIMITS AND REMAINING WORK
The Wine source changes are partial, local experiments. Native Windows
reference runs and broader platform coverage remain incomplete. Each component
README records its precise limitations. The extracted portable test recipes
have syntax/applicability checks, but were not all rerun after sanitization.
Headless CODESYS startup was not validated; graphical startup is the tested
workflow. No result here promises every monitor, suspend/resume or IDE issue
is fixed. The installation remains dependent on the matching patched runtime.

CONTRIBUTION ROUTE AND AI DISCLOSURE
AI assisted the investigation, generated code/tests and prepared this bundle.
Wine maintainers explicitly reject LLM-generated code/tests as contributions.
Do not submit the enclosed code as an eligible Wine merge request or conceal
its origin. Factual bug evidence, application symptoms and the NLS workaround
can support an independently authored upstream fix; consult the maintainer.
Draft bug reports are included, not posted. Verify existing issue status before
posting, especially globalization bug 59679. No WineHQ submission is claimed.

Official maintainer statement:
https://list.winehq.org/hyperkitty/list/wine-gitlab%40list.winehq.org/thread/ABYYL5GDG2JA7P25CUY7V3W5BJ3MGWLD/
Wine code contributions use https://gitlab.winehq.org/wine/wine, not its GitHub
mirror. Existing culture bug: https://bugs.winehq.org/show_bug.cgi?id=59679

PROVENANCE AND CONTENT BOUNDARY
The Wine source patches contain Wine context and retain the upstream license;
see LICENSE and LICENSE-NOTICE.txt for LGPL-2.1-or-later licensing and scope.
AI-generated material is provided as an experimental reference, without
claiming Wine maintainers accept its provenance. Do not remove existing
notices or the AI disclosure.
No proprietary installers/DLLs, Wine prefix, licenses, credentials, PLC source,
private project names, customer data, machine paths, or hostnames are included.
SHA256SUMS records every file other than itself.
