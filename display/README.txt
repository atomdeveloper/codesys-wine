EXPERIMENTAL DISPLAY-CACHE REFERENCE — NOT A WINE CODE SUBMISSION

The patch, C probes, Python harness and build wrapper were generated with an
LLM. Wine's contribution policy does not accept LLM-generated code or tests.
Do not submit this material to Wine as a patch/test contribution, and do not
remove the generation disclosure. See the official maintainer statement linked
in upstream-check.json. It is retained as a local experimental
reference. A factual bug report with transparent reproduction evidence may
help a maintainer investigate and independently implement an accepted fix.

Observed failure
----------------
A persistent process primes its XRandR current-mode cache. After the host moves
an output, a fresh Wine process sees the correct layout and the persistent
process can read that correct shared layout. If the persistent process then
requests full display-device enumeration, it can overwrite the shared layout
with its old process-local geometry. A fresh process subsequently sees that
regressed geometry too. This can affect monitor placement and hit testing.

The local experiment invalidates the selected backend's process-local settings
cache before full device enumeration. Only XRandR 1.4 implements the optional
callback. All settings-handler constructors are zero-initialized. No work-area
heuristic, event pumping, DPI policy, win32u change or host-layout change is
included in the patch. Rebuild the complete winex11 Unix module because its
private handler structure changes; do not swap a binary between Wine versions.

Recorded results
----------------
The complete private-Xorg suite has 21 checks after explicit initialization:
  rebuilt unpatched driver: 12 failures / 21 checks;
  locally patched driver:    0 failures / 21 checks.

The initial fresh-prefix snapshot reports just the primary monitor on both
variants. It is preserved separately, not counted as a patch success.
Movement, primary-output change, resizing, stable refresh, output disable,
reattach with a different primary, and stable refresh after reconnect are
covered. Both dummy outputs expose multiple modes. Actual /proc module maps
and hashes establish which winex11.so and unchanged win32u.so were loaded.
See recorded-results.json and provenance.json. Those files omit private paths.

The shipped original driver and rebuilt unpatched driver also both failed the
same 6 of 11 checks in an earlier shorter suite. The changed compiler/build
alone did not remove the failure. The local patched driver passed all 11.

Scope and caveats
----------------
* This is a Wine/X11 regression reproducer, not a native Windows conformance
  test. The persistent probe uses Wine's private NtUserCallNoParam operation
  NtUserCallNoParam_DisplayModeChanged, resolved by name and built against
  matching ntuser.h. Do not assume the private opcode is stable on Windows.
* monitor-probe.c uses public Windows display APIs and can separately serve as
  a native Windows observation aid, but no native Windows execution occurred.
* Fresh process B can itself trigger enumeration. The evidence proves stale
  process refresh corruption, not automatic event delivery in isolation.
* No mouse automation, screenshots, application-window inspection, real
  display rearrangement or physical docking test was performed by the suite.
* Rotation, mixed DPI, multiple GPUs, XRandR 1.0, XF86VidMode, virtual desktop,
  and modeset-emulation cases were not behaviorally tested. Older backends have
  a null callback; review is not a replacement for their regression tests.
* Host changes during multi-call XRandR enumeration are still possible; this
  patch does not create an atomic server snapshot or promise every display bug
  is fixed. The shared display state must be initialized before comparison.
* The full module's dynamic imports/exports and DT_NEEDED/SONAME matched the
  reference modules. Build flags differ slightly from the distributed binary;
  the identically rebuilt unpatched baseline controls for that distinction.

Local reproduction
------------------
Requirements: a matching configured/built Wine source tree and isolated Wine
runtime, Xorg with the dummy driver, Python 3.9+, xrandr, xauth, xdpyinfo, and
the matching PE cross compiler (Clang was used in the recorded run).

Make a private module directory containing drivers/dummy_drv.so only. It can
come from a distribution package extracted without installing it. Do not pass
the normal Xorg module directory containing physical GPU drivers.

Build the probes against each matching Wine build:
  WINE_TARGET_CC=clang bash build-probes.sh WINE_SOURCE WINE_BUILD

Run once with an isolated unpatched runtime and once with its patched copy:
  python3 run-regression.py --runtime WINE_RUNTIME \
      --dummy-module-dir PRIVATE_DUMMY_MODULE_DIR \
      --xorg /usr/lib/xorg/Xorg --label baseline

The runtime must have bin/wine and bin/wineserver. Use a different label for
the candidate. The harness chooses a free private display in :180..:219,
creates a fresh prefix under its own run directory and uses an Xauthority
cookie. It disables Xorg input/GPU autoconfiguration and TCP listening.
All xrandr commands target that private display. Cleanup targets only that
fresh Wine prefix and the private Xorg child. Never point it at a live prefix.

The portable wrapper adds required path arguments, path validation and a
failure exit status. The C sources and test sequence are unchanged from the
recorded experiment. Only static syntax/privacy checks were run when preparing
this bundle; no Wine or Xorg processes were launched again. Generated run logs
can contain local filesystem and hardware details: review them before sharing.

Upstream comparison
-------------------
See upstream-check.json. The four-file patch dry-runs against the recorded
current upstream commit. That does not establish that an unbuilt upstream
runtime has the same behavior. Related historical event-pumping work should
be considered by a maintainer before deciding on an independent fix.

No commits, publication, Wine launches, live prefix edits or runtime deployment
were performed while preparing this material.
