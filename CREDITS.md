# Credits and licenses

ConkerLive-Reloaded-PS5-Builder as a whole is under the GNU General Public License, version 3 (`LICENSE`).

| Part | By | License | Used for |
| --- | --- | --- | --- |
| [Live & Recompiled](https://github.com/Mabec-games/live-and-recompiled) | Mabec-games and contributors | GPL-3.0 | The recompiler, the Xbox runtime and the renderer (`engine`) |
| [Xbox XBE Recomp](https://github.com/TGP482/XboxXBERecomp) | TGP482 and contributors | See `engine/THIRD_PARTY.txt` | What Live & Recompiled is built on |
| [TheSimpsonsGame-PS5-Builder](https://github.com/LoZazaMastro/TheSimpsonsGame-PS5-Builder) | LoZazaMastro | GPL-3.0 | The model for the builder; start-up code, native runtime files, link and package scripts in `ps5/prospero` |
| [PS5_Mesa, PS5_PayloadSDK](https://github.com/mihawk-99) | Mihawk-99, the Mesa authors | MIT; SDK GPL-3.0-or-later | RADV, the Vulkan driver (changed by `ps5/radv/radv-submit-thread.patch`); the PS5 SDK |
| [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) | John Törnblom and contributors | GPL-3.0-or-later | The PS5 SDK |
| ps5-native-app-boilerplate | BlackBearReloaded | GPL-3.0-or-later | Native start-up and ELF/SELF tools |
| [UnleashedRecomp-Prospero](https://github.com/Nazky/UnleashedRecomp-Prospero) | Nazky and contributors | GPL-3.0 | Build of RADV and tools |
| [PS5SX2](https://github.com/Swordpdf/PS5SX2) | swordpdf | GPL-3.0-or-later | Fixes to RADV's waits (`ps5/radv/ps5sx2-waits.patch`) |
| ReXGlue / Xenia | Tom Clay; Ben Vanik and Xenia contributors | BSD 3-clause | Headers in `ps5/inc` |
| [glslang](https://github.com/KhronosGroup/glslang), Vulkan-Headers | Khronos Group and others | BSD, MIT, Apache-2.0 | Shader compiler, headers |
| [Dear ImGui](https://github.com/ocornut/imgui), [volk](https://github.com/zeux/volk), [toml++](https://github.com/marzer/tomlplusplus), [Zydis](https://github.com/zyantific/zydis), [VMA](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) | Their authors | MIT | Settings screen, Vulkan loading and memory, settings file, disassembly |
| [SDL3](https://www.libsdl.org) | Sam Lantinga and contributors | zlib | Headers; the library itself is not used on the PS5 |
| [Roboto](https://github.com/googlefonts/roboto-2) | Google | Apache-2.0 | Letters on the console |
| [LLVM, Clang, LLD](https://llvm.org), [llvm-mingw](https://github.com/mstorsjo/llvm-mingw) | LLVM contributors, Martin Storsjö | Apache-2.0 with LLVM exceptions, ISC | The compiler in the release |
| [stb](https://github.com/nothings/stb) | Sean Barrett | Public domain / MIT | Pictures in the builder |
| [LibAtrac9](https://github.com/Thealexbarney/LibAtrac9) | Alex Barney | MIT | Tables of the encoder for the home screen's music |
| [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) | Xintao Wang and others | BSD-3-Clause | The network `realesr-general-x4v3` (`builder/upscale.bin`), which redraws the disc's picture for 4K |

What was changed in `engine`: `src/conker/console` is new; elsewhere search for `__PROSPERO__` and `XBE_CONSOLE`. The renderer also makes shaders on
threads of their own, can lower its resolution by itself, and has the picture settings.

*Conker: Live & Reloaded* and *Xbox* are trademarks of Microsoft and Rare. *PlayStation* and *PS5* are trademarks of Sony Interactive Entertainment.
This project is not affiliated with any of them.
