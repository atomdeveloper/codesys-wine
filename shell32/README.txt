Shell32 RemoveDataBlock: local experimental fix and factual bug evidence

STATUS
The patch and local regression were generated with an LLM. They are experimental
reference material, NOT upstream-ready Wine contributions. Wine's clean-room
policy excludes LLM-generated code/tests; human review does not remove that
provenance. No submission, commit, publication or authorship sign-off is included.
An independent contributor should use the factual failure evidence and public
API behavior, obtain native Windows observations, and author any Wine contribution
in accordance with Wine policy. Do not conceal or relabel this provenance.

FILES
- BUG-EVIDENCE.txt: observed failure, manual API sequence and validation limits.
- EXPERIMENTAL-AI-GENERATED.patch: exact source change used locally.
- local-regression.c: exact 133-check local harness used in the recorded A/B run.
- validation.json: portable source/build provenance and results without local paths.
- baseline-summary.txt / patched-summary.txt: local test output, no host identifiers.
- LICENSE-LGPL-2.1.txt: license accompanying the Wine source.
- SHA256SUMS: integrity of the files in this directory.

The code is provided to explain and reproduce an experiment, not as a suggested
Wine merge request. The regression intentionally encodes some existing Wine
behavior (legacy product block 7 and E_NOTIMPL for other signatures); it is NOT a
Windows conformance test. No native Windows run was performed.

REPRODUCING THE LOCAL EXPERIMENT
Use a separate Wine checkout/build and a disposable prefix. The tested source
was Wine-ADV11.20, snapshot66caeb4; its exact archive is in validation.json.
From a matching checkout, first check the patch without applying it:
  git apply --check /path/to/EXPERIMENTAL-AI-GENERATED.patch
Build unmodified and patched shell32 modules using the same configuration.
The standalone C test uses Win32 COM headers and links ole32, shell32 and uuid;
it was built with Wine's winegcc/LLVM20 toolchain. A conventional MinGW build
command is a portability suggestion, not an additional tested build:
  x86_64-w64-mingw32-gcc -std=c99 -o local-regression.exe local-regression.c -lole32 -lshell32 -luuid
Run only in a disposable prefix against the chosen built runtime; do not replace
a distribution module or an active application's DLL to reproduce this report.
The harness saves/reloads a temporary .lnk, deletes it, and never executes its
target. Set WINEDLLOVERRIDES=winemenubuilder.exe=d to avoid desktop integration.

The successful test used a separate complete runtime overlay containing only the
changed x64 shell32 module. A copy into prefix/system32 with shell32=n,b did NOT
load the desired module in this build, because it retained Wine's builtin marker.
Verify the loaded native module path and SHA256, not just the Windows DLL name.
The original harness supports --hold-ms 2000 for independent loader inspection.

Public references and Wine policy links are listed in validation.json.
