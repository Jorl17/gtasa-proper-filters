"""Put shader/ps2_filter.hlsl into a copy of Proper Shaders' RockstarFilters.psfx.

    python tools/build_shader.py <original RockstarFilters.psfx> <output file>

In a .psfx file each shader is stored as its length in 32-bit words followed by its Direct3D 9 bytecode. We compile
our shader with d3dcompiler_47.dll and replace the one shader that has g_vLayerShift, the PS2 filter. We work only on
the file of version 12-26, which we recognise by its SHA-256."""
import ctypes, hashlib, pathlib, struct, sys

ORIGINAL_SHA256 = "272ee598c8279978b9782c0006e4edfa8bef81c70104554b831f17e59f23077c"
PIXEL_SHADER_3_0 = struct.pack("<I", 0xFFFF0300)


def compile_shader(path, profile=b"ps_3_0"):
    dll = ctypes.WinDLL("d3dcompiler_47")
    source = path.read_bytes()
    code, errors = ctypes.c_void_p(), ctypes.c_void_p()

    def blob_bytes(blob):
        table = ctypes.cast(ctypes.cast(blob, ctypes.POINTER(ctypes.c_void_p))[0], ctypes.POINTER(ctypes.c_void_p))
        pointer = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(table[3])(blob)
        size = ctypes.WINFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p)(table[4])(blob)
        return ctypes.string_at(pointer, size)

    result = dll.D3DCompile(source, ctypes.c_size_t(len(source)), path.name.encode(), None, None, b"main", profile,
                            1 << 15, 0, ctypes.byref(code), ctypes.byref(errors))  # 1 << 15: optimization level 3
    if result != 0:
        sys.exit(blob_bytes(errors).decode() if errors else f"D3DCompile failed: {result & 0xFFFFFFFF:#x}")
    return blob_bytes(code)


def ps2_shader_span(data):
    """Return the start and the length in bytes of the PS2 filter's bytecode."""
    at, found = 0, []
    while (at := data.find(PIXEL_SHADER_3_0, at)) >= 0:
        length = 4 * struct.unpack_from("<I", data, at - 4)[0]
        code = data[at:at + length]
        if len(code) == length and code.endswith(b"\xff\xff\x00\x00"):
            if b"g_vLayerShift" in code:
                found.append((at, length))
            at += length
        else:
            at += 1
    if len(found) != 1:
        sys.exit(f"expected one shader with g_vLayerShift, found {len(found)}")
    return found[0]


def main():
    original, output = map(pathlib.Path, sys.argv[1:3])
    data = original.read_bytes()
    if hashlib.sha256(data).hexdigest() != ORIGINAL_SHA256:
        sys.exit("this is not RockstarFilters.psfx of Proper Shaders 12-26")
    at, length = ps2_shader_span(data)
    code = compile_shader(pathlib.Path(__file__).parent.parent / "shader" / "ps2_filter.hlsl")
    output.write_bytes(data[:at - 4] + struct.pack("<I", len(code) // 4) + code + data[at + length:])


if __name__ == "__main__":
    main()
