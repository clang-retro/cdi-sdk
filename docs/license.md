# License

Copyright (C) clang-retro contributors.

The clang-retro CD-i SDK is free software under the Apache License v2.0
with LLVM Exceptions (`Apache-2.0 WITH LLVM-exception`), the license of
the LLVM Project. The full text is in [LICENSE](../LICENSE). If you
compile a program with the SDK and parts of the SDK go into the program,
the LLVM exception lets you distribute the program without the notices
that sections 4(a), 4(b) and 4(d) of the license ask for.

Some files come from the
[CD-i toolkit](https://github.com/mi16jamie-cmyk/cd-i-Toolkit) and are
under the MIT license. Their full text is in
[lib/kit/LICENSE](../lib/kit/LICENSE). These files are `include/cdi.h`,
the files in `lib/kit`, the `hello`, `rockrun` and `bench` examples in
`examples/kit`, and `mkgfx.py`, `mksfx.py`,
`adpcm.py`, `mkstream.py`, `mkpatch.py`, `mkfont.py` and `mkbridge.py`
in `tools`. Each of these files has an `SPDX-License-Identifier: MIT`
line. The MIT license lets you distribute programs that contain libcdi.
Keep the copyright notice and the license text with copies of the
source.

cdi-sdk does not contain files of a Win32 SDK. `tools/build-sdk-savers.sh`
copies the files of a screen saver from an SDK that you supply (see
[Screen savers from a Win32 SDK](sdk-samples.md)). The license of your
SDK applies to the result.

Each contributor keeps the copyright in their own work and contributes
it under the same license; refer to [CONTRIBUTING.md](../CONTRIBUTING.md).
