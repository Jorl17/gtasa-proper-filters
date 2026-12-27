# Porting the colour filter styles to another version of Proper Shaders

`filters.c` is tied to one function of `ProperShaders.asi` 12-26: the one that reads `[RockstarFilters]` from
`ProperShaders - PostFX.ini` into a settings block. Its address, its first bytes, the offsets of the values in the
block and the two places of the 0..2 clamp of `ColorFilter` all come from that version. When the first bytes do not
match, the add-on does nothing and writes a line to `AppRecipes.ProperShadersFilters.log`, so a new version keeps
[Proper Shaders](https://www.patreon.com/djjr)' own three filters.

Addresses are for the image base `0x10000000`; the add-on works with the offset from the base (RVA).

## 1. The function

`READ_FILTERS_RVA = 0xE8CE0` (address `0x100E8CE0`).

To find it, find where the string `ColorFilterIntensity` (or `ScreenExpOffset_Day`) is used: the function that uses it
also reads `ColorFilter` with the integer reader and the other values with the float reader. `tools/ghidra/DumpPs.java`
decompiles it (look for the function that uses `"ColorFilter"` with `"RockstarFilters"`).

It is a `thiscall` function: the settings block in ECX and one argument on the stack, which it reads at `[ebp+8]` and
removes with `ret 4`. The hook must take that argument and pass it on; with only the settings block the game crashes
at start. Check the end of the function for `retl $0x4`.

## 2. The first bytes

`kExpected` holds the first 0x35 bytes. Two of them are absolute addresses that move with the base (`mov esi, imm32`
at +0x22 and `mov dword [eax], imm32` at +0x31); the check adds the difference between the load address and
`0x10000000` to them. The hook moves the first six bytes (`push ebp; mov ebp, esp; and esp, -8`) into a trampoline;
check that a new version still starts with whole instructions without relative addresses in those six bytes.

## 3. The settings block

After each read, the function stores the value with `mov [edi + offset], ...`. In 12-26:

| Key | Offset |
|---|---|
| `ColorFilter` | `0x04` |
| `ColorFilterIntensity` | `0x08` |
| `ScreenExpOffset_Day` | `0x0C` |
| `ScreenExpOffset_Night` | `0x10` |
| `WhitePointOverride` | `0x14` |
| `GammaOffset` | `0x18` |

Read them from the disassembly: each `calll` of the float reader with the key's name is followed by
`movss %xmm0, <offset>(%edi)`, or by a clamp and `movl %eax, <offset>(%edi)`.

## 4. The clamp of ColorFilter

[Proper Shaders](https://www.patreon.com/djjr) clamps `ColorFilter` to 0..2. The F4 editor passes its unsaved values through this function, so our
styles must survive it: the add-on raises the limit to 127 in two places, the stored limit `mov dword [esp+0x1c], 2`
(its `2` at +0x13) and `cmp edx, 2` right after the integer read of `ColorFilter` (its `2` at +0x6E). Find both in the
first lines of the function: the limit is stored before the first read, and the compare comes right after the call
that reads `ColorFilter`.

## 5. The dropdown

Nothing to port: the F4 editor builds the Color filter dropdown from the `{0=...|1=...}` list in the comment after
`ColorFilter`, and the add-on writes its style names into that list at start.

## 6. The sun star fade

`filters.c` also changes how [Proper Shaders](https://www.patreon.com/djjr) hides the sun's star (`[SimulateHDR] StarFlare_Sun`) behind buildings.
It needs three places in `ProperShaders.asi` and three in `gta_sa.exe`.

### Why

The pixel shader of the `StarExtract` pass in `resources\shaders\SimulateHDR.psfx` tests the depth at 5 points around
the sun on every frame and counts the ones that see sky (depth above 0.99). The star's strength is that count times
0.2, so it can only be 0, 20, 40, 60, 80 or 100 %, and it changes in one frame. With the star at strength 2, hiding the
sun dropped the whole picture by about 11 % in one or two frames. The test only runs while `g_StarSunProbe.z` is above
0.5, and the star's colour `g_StarSunColor` multiplies everything the shader adds for the sun.

To read the shader: the `.psfx` file holds Direct3D 9 bytecode. Each shader starts with the version token
`00 03 FF FF` (ps_3_0) and ends with `FF FF 00 00`. `D3DDisassemble` from `d3dcompiler_47.dll` turns each blob into
text with its parameter names and registers; the one with `g_StarSunProbe` (c6) and `StarDepth` (s0) is
`StarExtract`.

### The places in ProperShaders.asi

| What | 12-26 address | How to find it |
|---|---|---|
| Set a shader vector by name, `thiscall (effect, name, const float *value)`, `ret 8` | `0x100fe440`, first bytes `55 8B EC 83 EC 0C` | the function called right after `push offset "g_StarSunProbe"` |
| The call that sets `g_StarSunColor` | `0x100b089e` (`E8` + rel32) | the `call` after `push 0x1030e3a8`, the address of the string `g_StarSunColor` |
| The call that sets `g_StarSunProbe` | `0x100b08ae` (`E8` + rel32) | the `call` after `push 0x1030e398`, the address of `g_StarSunProbe` |

Search the disassembly (`llvm-objdump -d --no-show-raw-insn ProperShaders.asi`) for `pushl $0x<string address>`; the
next `calll` is the call to redirect. `tools/ghidra/DumpPs.java` with the strings `g_StarSun` and `g_StarSunProbe`
decompiles the function around them (`FUN_100b0450` in 12-26).

We point only those two calls at our functions. The colour call multiplies the colour by how much of the sun is
visible, faded over `kSunFadeSeconds` (0.35 s). The probe call sets `z` to 0, which turns the shader's own test off.

### The places in gta_sa.exe 1.0 US

| What | Address | Checked bytes |
|---|---|---|
| `CWorld::GetIsLineOfSightClear(from, to, buildings, vehicles, peds, objects, dummies, seeThrough, cameraIgnore)`, cdecl | `0x56A490` | `83 EC 5C 66 81 3D 78 CD B7 00` |
| `TheCamera`; its matrix pointer is at +0x14, the position at +0x30 in the matrix | `0xB6F028` | |
| `CTimeCycle::m_VectorToSun[16]` and `CTimeCycle::m_CurrentStoredValue` | `0xB7CA50`, `0xB79FD0` | |

These come from gta-reversed (`RH_ScopedInstall` and `StaticRef` lines in `World.cpp` and `TimeCycle.h`).

When any checked byte differs, the add-on logs "the sun star keeps its own test" and leaves the star as [Proper Shaders](https://www.patreon.com/djjr)
made it.
