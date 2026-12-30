# Third-party software

The MIT license in LICENSE covers Cloudscreen's own source code. It does not change the terms of bundled dependencies.

## Qt Base 6.12.1

Copyright (C) The Qt Company Ltd. and other contributors. Cloudscreen uses dynamically linked Qt Core, Gui, Widgets and Qt Base plugins under the GNU Lesser General Public License, version 3. The portable package includes the LGPLv3 and GPLv3 texts under `licenses/Qt/LICENSES`, plus the upstream Qt Base component inventory and notices. Components embedded in Qt retain their respective terms.

The [matching Qt Base source archive](https://github.com/Clouds-Na/Cloudscreen/releases/download/v4.0.0/qtbase-everywhere-src-6.12.1.tar.xz) is distributed alongside the binary. [Upstream archive](https://download.qt.io/official_releases/qt/6.12/6.12.1/submodules/qtbase-everywhere-src-6.12.1.tar.xz).

You may modify or replace the Qt libraries with compatible versions and reverse engineer the application to debug these modifications. Close the program, replace the Qt DLLs and corresponding plugins in the extracted directory with ABI-compatible builds, then relaunch it. No signature checks restrict replacement.

## MinGW-w64 GCC 15.1

The GCC runtime libraries libgcc and libstdc++ are distributed under GPLv3 with the GCC Runtime Library Exception. See `licenses/GCC/COPYING3` and `licenses/GCC/COPYING.RUNTIME`. The winpthreads license and copyright notices are in `licenses/winpthreads/COPYING`.
