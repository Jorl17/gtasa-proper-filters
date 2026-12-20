# Porting the colour filter styles to another version of Proper Shaders

`filters.c` is tied to one function of `ProperShaders.asi` 12-26: the one that reads `[RockstarFilters]` from
`ProperShaders - PostFX.ini` into a settings block. Its address, its first bytes, the offsets of the values in the
block and the two places of the 0..2 clamp of `ColorFilter` all come from that version. When the first bytes do not
match, the add-on does nothing and writes a line to `AppRecipes.ProperShadersFilters.log`, so a new version keeps
Proper Shaders' own three filters.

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

Proper Shaders clamps `ColorFilter` to 0..2. The F4 editor passes its unsaved values through this function, so our
styles must survive it: the add-on raises the limit to 127 in two places, the stored limit `mov dword [esp+0x1c], 2`
(its `2` at +0x13) and `cmp edx, 2` right after the integer read of `ColorFilter` (its `2` at +0x6E). Find both in the
first lines of the function: the limit is stored before the first read, and the compare comes right after the call
that reads `ColorFilter`.

## 5. The dropdown

Nothing to port: the F4 editor builds the Color filter dropdown from the `{0=...|1=...}` list in the comment after
`ColorFilter`, and the add-on writes its style names into that list at start.
