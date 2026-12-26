#!/usr/bin/env python3
"""Builds the shader include files from runtime/shaders/*.hlsl (run it after editing a shader):

  runtime/shaders/gpu_hlsl.inc, present_hlsl.inc   the HLSL text, which the Direct3D 11 renderer compiles at start
                                                    when it has no precompiled shaders for it
  runtime/shaders/gpu_dxbc.inc, present_dxbc.inc   the same shaders precompiled for Direct3D 11 (DXBC), made with
                                                    fxc.exe from the Windows SDK, with the SHA-256 of the HLSL text
  runtime/sdl/shaders_spirv.inc                     SPIR-V for the SDL GPU renderer (Vulkan), compiled here with DXC
  runtime/sdl/shaders_d3d12.inc                     the same shaders for its Direct3D 12 driver (DXBC, shader model
                                                    5.1), made with fxc.exe, with the SHA-256 of the HLSL texts

The outputs are committed, so building the game needs no shader compiler. DXC (with SPIR-V support, as in
Microsoft's release builds or the Vulkan SDK): the DXC environment variable, else ../tools/dxc next to the
repository (bin/x64/dxc.exe on Windows, bin/dxc elsewhere), else dxc on the PATH. fxc.exe: the FXC environment
variable, else the newest one in the Windows 10/11 SDK (also found from WSL), else fxc on the PATH. Without fxc
(Linux, macOS) the DXBC files are kept as they are, with a warning when they no longer match the HLSL: build.bat
then stops until this runs again where fxc is. shaders_d3d12.inc is kept and warned about in the same way.

Another build of DXC may write other SPIR-V for the same HLSL (its ids are numbered differently). KEEP_SPIRV=1 in the
environment keeps the committed shaders_spirv.inc, for a change that Vulkan does not see; without DXC it is kept too,
with a warning. The Direct3D 12 shaders are checked against that file, whose entry points, stages and numbers of
samplers and uniform buffers the game uses for both: registers and their spaces, the vertex inputs, and what each
pixel shader takes from the vertex shaders it is drawn with (PAIRS).

  python tools/build_shaders.py
"""
import glob, hashlib, os, re, shutil, struct, subprocess, sys, tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SHADERS = os.path.join(ROOT, "runtime", "shaders")

# name in shaders_spirv.inc, source, entry point, stage, defines
SPIRV = [
    ("vs_main", "gpu.hlsl", "vs_main", "vs", ["VERTEX"]),
    ("vs_rect", "gpu.hlsl", "vs_rect", "vs", ["VERTEX"]),
    ("vs_full", "gpu.hlsl", "vs_full", "vs", ["VERTEX"]),
    ("ps_main", "gpu.hlsl", "ps_main", "ps", []),
    ("ps_sample", "gpu.hlsl", "ps_main", "ps", ["PER_SAMPLE"]),  # SSAA: shaded per sample
    ("ps_upload", "gpu.hlsl", "ps_upload", "ps", []),
    ("ps_fill", "gpu.hlsl", "ps_fill", "ps", []),
    ("ps_down", "gpu.hlsl", "ps_down", "ps", []),
    ("ps_copy", "gpu.hlsl", "ps_copy", "ps", []),
    ("ps_fxaa", "gpu.hlsl", "ps_fxaa", "ps", []),
    ("ps_glyph", "gpu.hlsl", "ps_glyph", "ps", []),
    ("vs_bake", "gpu.hlsl", "vs_bake", "vs", ["VERTEX"]),  # xBR cache cells
    ("ps_bake", "gpu.hlsl", "ps_bake", "ps", []),
    ("vs_ground", "gpu.hlsl", "vs_ground", "vs", ["VERTEX"]),  # the HD ground from the card's memory
    ("vs_model", "gpu.hlsl", "vs_model", "vs", ["VERTEX"]),  # HD models worked out on the processor
    ("vs_body", "gpu.hlsl", "vs_body", "vs", ["VERTEX"]),  # the HD buddies' bodies from the card's memory
    ("vs_solid", "gpu.hlsl", "vs_solid", "vs", ["VERTEX"]),  # things of flat faces from the card's memory
    ("vs_present", "present.hlsl", "vs_main", "vs", ["VERTEX"]),
    ("ps_present", "present.hlsl", "ps_main", "ps", []),
    ("ps_overlay", "present.hlsl", "ps_overlay", "ps", []),
    ("ps_fmv_deblock", "present.hlsl", "ps_fmv_deblock", "ps", []),  # movies, fmv_filter = sharp
    ("ps_fmv_scale", "present.hlsl", "ps_fmv_scale", "ps", []),
    ("ps_fmv_sharpen", "present.hlsl", "ps_fmv_sharpen", "ps", []),
]
# the vertex shaders each pixel shader is drawn with (gpu_sdlgpu.cpp: k_progs; sdl_present.cpp)
FROM_VERTICES = ["vs_main", "vs_ground", "vs_model", "vs_body", "vs_solid"]
PAIRS = {
    "ps_main": FROM_VERTICES, "ps_sample": FROM_VERTICES, "ps_bake": ["vs_bake"],
    "ps_upload": ["vs_rect"], "ps_fill": ["vs_rect"], "ps_down": ["vs_rect"], "ps_copy": ["vs_rect", "vs_full"],
    "ps_glyph": ["vs_full"], "ps_fxaa": ["vs_full"],
    "ps_present": ["vs_present"], "ps_overlay": ["vs_present"],
    "ps_fmv_deblock": ["vs_present"], "ps_fmv_scale": ["vs_present"], "ps_fmv_sharpen": ["vs_present"],
}
# the Direct3D 11 shaders, as the game builds them (gpu_d3d11.cpp, platform.cpp): set, source, then per shader the
# entry point, the target and the text the game puts before the HLSL. The game looks a precompiled shader up by
# these three, so one it asks for differently is compiled at start instead of taken from here
DXBC = [
    ("gpu", "gpu.hlsl", [
        ("vs_main", "vs_5_0", ""), ("vs_rect", "vs_5_0", ""), ("vs_full", "vs_5_0", ""),
        ("ps_main", "ps_5_0", ""), ("ps_main", "ps_5_0", "#define PER_SAMPLE 1\n"),  # SSAA: shaded per sample
        ("ps_upload", "ps_5_0", ""), ("ps_fill", "ps_5_0", ""), ("ps_down", "ps_5_0", ""), ("ps_copy", "ps_5_0", ""),
        ("ps_resolve", "ps_5_0", ""), ("ps_copy_ms", "ps_5_0", ""), ("ps_fxaa", "ps_5_0", ""), ("ps_glyph", "ps_5_0", ""),
        ("vs_bake", "vs_5_0", ""), ("ps_bake", "ps_5_0", ""),  # xBR cache cells
        ("vs_ground", "vs_5_0", ""),  # the HD ground from the card's memory
        ("vs_model", "vs_5_0", ""), ("vs_body", "vs_5_0", ""),  # HD models worked out on the processor, buddies' bodies
        ("vs_solid", "vs_5_0", ""),  # things of flat faces from the card's memory
    ]),
    ("present", "present.hlsl", [("vs_main", "vs_5_0", ""), ("ps_main", "ps_5_0", ""), ("ps_overlay", "ps_5_0", ""),
                             ("ps_fmv_deblock", "ps_5_0", ""), ("ps_fmv_scale", "ps_5_0", ""), ("ps_fmv_sharpen", "ps_5_0", "")]),
]
PIECE = 15000  # MSVC takes at most ~16 KB per string literal; the pieces are joined by the compiler


def find_dxc():
    """dxc, or None when there is none here"""
    if os.environ.get("DXC"):
        return os.environ["DXC"]
    local = os.path.join(os.path.dirname(ROOT), "tools", "dxc", "bin", "x64" if os.name == "nt" else "", "dxc.exe" if os.name == "nt" else "dxc")
    if os.path.isfile(local):
        return local
    return shutil.which("dxc")


def find_fxc():
    """fxc.exe, or None when there is none here"""
    if os.environ.get("FXC"):
        return os.environ["FXC"]
    pf = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)") if os.name == "nt" else "/mnt/c/Program Files (x86)"
    kits = glob.glob(os.path.join(pf, "Windows Kits", "10", "bin", "10.*", "x64", "fxc.exe"))
    if kits:
        return max(kits, key=lambda p: [int(x) for x in re.findall(r"\d+", os.path.basename(os.path.dirname(os.path.dirname(p))))])
    return shutil.which("fxc") or shutil.which("fxc.exe")


def reflect(name, stage, words):
    """The resources an SDL GPU shader declares, from its SPIR-V: (samplers, uniform buffers). SDL's layout:
    vertex textures in set 0 and uniforms in set 1, fragment textures in set 2 and uniforms in set 3, each
    numbered from 0 (the slot). Textures must be combined image-samplers; anything else stops the build."""
    deco, types, var_type = {}, {}, {}
    i = 5
    while i < len(words):
        n, op = words[i] >> 16, words[i] & 0xFFFF
        if n == 0:
            sys.exit(name + ": bad SPIR-V")
        args = words[i + 1:i + n]
        if op == 71 and len(args) >= 3 and args[1] in (33, 34):  # OpDecorate <id> Binding|DescriptorSet <n>
            deco.setdefault(args[0], {})[args[1]] = args[2]
        elif op in (25, 27, 30):  # OpTypeImage, OpTypeSampledImage, OpTypeStruct <result>
            types[args[0]] = op
        elif op == 32:  # OpTypePointer <result> <storage class> <type>
            types[args[0]] = ("ptr", args[2])
        elif op == 59:  # OpVariable <type> <result> <storage class>
            var_type[args[1]] = args[0]
        i += n
    tex_set, ubo_set = (0, 1) if stage == "vs" else (2, 3)
    slots = {tex_set: set(), ubo_set: set()}
    for vid, d in deco.items():
        dset, binding = d.get(34), d.get(33)
        if dset is None or binding is None:
            continue
        ptr = types.get(var_type.get(vid))
        kind = types.get(ptr[1]) if isinstance(ptr, tuple) else None
        want = 27 if dset == tex_set else 30 if dset == ubo_set else None
        if want is None:
            sys.exit("%s: a resource in descriptor set %d (a %s shader uses sets %d and %d)" % (name, dset, stage, tex_set, ubo_set))
        if kind != want:
            sys.exit("%s: set %d binding %d is not a %s" % (name, dset, binding, "combined image-sampler" if want == 27 else "uniform buffer"))
        slots[dset].add(binding)
    return tuple(max(slots[k]) + 1 if slots[k] else 0 for k in (tex_set, ubo_set))


def write_if_changed(path, text):
    old = open(path, encoding="utf-8").read() if os.path.isfile(path) else None
    if old == text:
        return False
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    os.replace(tmp, path)
    return True


def hlsl_text(name):
    """a shader's source as the game embeds it (lines end in \\n), and its SHA-256"""
    src = open(os.path.join(SHADERS, name), encoding="utf-8").read()
    return src, hashlib.sha256(src.encode("utf-8")).hexdigest()


def hlsl_inc(set_name, name):
    src, sha = hlsl_text(name)
    if ')HLSL"' in src:
        sys.exit(name + ' contains the raw string delimiter )HLSL"')
    pieces, cur = [], ""
    for line in src.splitlines(keepends=True):
        if cur and len(cur) + len(line) > PIECE:
            pieces.append(cur)
            cur = ""
        cur += line
    pieces.append(cur)
    out = "// generated by tools/build_shaders.py from runtime/shaders/%s - do not edit\n" % name
    out += '#define %s_HLSL_SHA256 "%s"\n' % (set_name.upper(), sha)  # build.bat compares it with the DXBC's
    out += "".join('R"HLSL(%s)HLSL"\n' % p for p in pieces)
    return out


def c_string(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")


def fxc_compile(fxc, name, src, shaders):
    """compiles each (entry point, target, text put before the HLSL) of one source with fxc: their DXBC, in order"""
    codes = []
    wsl = os.name != "nt" and fxc.lower().endswith(".exe")  # fxc.exe run from WSL takes Windows paths
    with tempfile.TemporaryDirectory(dir=ROOT if wsl else None) as tmp:
        wtmp = subprocess.run(["wslpath", "-w", tmp], capture_output=True, text=True, check=True).stdout.strip() if wsl else tmp
        for i, (entry, target, prefix) in enumerate(shaders):
            hlsl, obj = os.path.join(tmp, "%d.hlsl" % i), os.path.join(tmp, "%d.dxbc" % i)
            with open(hlsl, "w", encoding="utf-8", newline="\n") as f:
                f.write(prefix + src)
            r = subprocess.run([fxc, "/nologo", "/O3", "/T", target, "/E", entry, "/Fo", "%s\\%d.dxbc" % (wtmp, i) if wsl else obj,
                                "%s\\%d.hlsl" % (wtmp, i) if wsl else hlsl],
                               capture_output=True, text=True)
            if r.returncode != 0 or not os.path.isfile(obj):
                sys.exit("%s %s (%s): %s" % (name, entry, target, (r.stderr or r.stdout).strip()))
            code = open(obj, "rb").read()
            if code[:4] != b"DXBC":
                sys.exit("%s %s (%s): fxc wrote no DXBC" % (name, entry, target))
            codes.append(code)
    return codes


def made_with(fxc):
    version = re.search(r"\d+\.\d+\.\d+\.\d+", fxc)
    return "with fxc%s - do not edit" % (" " + version.group(0) if version else "")


def c_bytes(var, code):
    body = ",\n".join("    " + ", ".join("0x%02X" % b for b in code[j:j + 16]) for j in range(0, len(code), 16))
    return "static const unsigned char %s[] = {\n%s\n};" % (var, body)


def dxbc_inc(fxc, set_name, name, shaders):
    """compiles one set with fxc from the exact text the game would compile (the HLSL after its prefix, with the
    game's flags: D3DCOMPILE_OPTIMIZATION_LEVEL3 is /O3) and returns the include file"""
    src, sha = hlsl_text(name)
    out = ["// generated by tools/build_shaders.py from runtime/shaders/%s %s" % (name, made_with(fxc)),
           '#define %s_DXBC_SHA256 "%s"' % (set_name.upper(), sha), ""]
    table = []
    for i, code in enumerate(fxc_compile(fxc, name, src, shaders)):
        entry, target, prefix = shaders[i]
        var = "k_dxbc_%s_%d" % (set_name, i)
        out.append(c_bytes(var, code))
        table.append('    {"%s", "%s", %s, %s, sizeof %s},' % (entry, target, c_string(prefix), var, var))
    out.append("")
    out.append("static const DxbcBlob k_dxbc_%s_blobs[] = {\n%s\n};" % (set_name, "\n".join(table)))
    out.append("static const DxbcSet k_dxbc_%s = {%s_DXBC_SHA256, k_dxbc_%s_blobs, sizeof k_dxbc_%s_blobs / sizeof k_dxbc_%s_blobs[0]};" %
               (set_name, set_name.upper(), set_name, set_name, set_name))
    return "\n".join(out) + "\n"


def dxbc_chunk(name, code, tag):
    for k in range(struct.unpack_from("<I", code, 28)[0]):
        at = struct.unpack_from("<I", code, 32 + 4 * k)[0]
        if code[at:at + 4] == tag:
            return code[at + 8:at + 8 + struct.unpack_from("<I", code, at + 4)[0]]
    sys.exit("%s: its DXBC has no %s" % (name, tag.decode()))


def dxbc_signature(name, code, tag):
    """a shader's inputs (ISGN) or outputs (OSGN): {(semantic, index): (kind of number, register, mask, the part of an
    input that is read)}; the kinds are 1 uint, 2 int, 3 float"""
    d = dxbc_chunk(name, code, tag)
    out = {}
    for k in range(struct.unpack_from("<I", d)[0]):
        text, index, _, kind, reg, mask, read = struct.unpack_from("<5I2B", d, 8 + 24 * k)
        out[d[text:d.index(b"\0", text)].decode().upper(), index] = (kind, reg, mask, read)
    return out


def spirv_inputs(words):
    """a vertex shader's inputs from its SPIR-V: {location: (kind of number, components)}, as dxbc_signature()'s"""
    types, location, var = {}, {}, {}
    i = 5
    while i < len(words):
        n, op = words[i] >> 16, words[i] & 0xFFFF
        args = words[i + 1:i + n]
        if op == 71 and args[1] == 30:  # OpDecorate <id> Location <n>
            location[args[0]] = args[2]
        elif op == 21:  # OpTypeInt <result> <width> <signed>
            types[args[0]] = (2 if args[2] else 1, 1)
        elif op == 22:  # OpTypeFloat <result>
            types[args[0]] = (3, 1)
        elif op == 23 and args[1] in types:  # OpTypeVector <result> <component type> <count> (not of bool)
            types[args[0]] = (types[args[1]][0], args[2])
        elif op == 32:  # OpTypePointer <result> <storage class> <type>
            types[args[0]] = types.get(args[2])
        elif op == 59 and args[2] == 1:  # OpVariable <type> <result> Input
            var[args[1]] = types[args[0]]
        i += n
    return {location[v]: t for v, t in var.items() if v in location}


def check_d3d12(name, vertex, code, samplers, uniforms, words):
    """stops unless a shader is laid out as SDL's Direct3D 12 driver binds it, with its SPIR-V's numbers: textures and
    samplers in space 0 and uniform buffers in space 1 (vertex), or in 2 and 3 (pixel); vertex inputs TEXCOORD<location>"""
    d = dxbc_chunk(name, code, b"RDEF")
    count, at = struct.unpack_from("<2I", d, 8)
    if d[28:32] != b"\x13\x13D%" or struct.unpack_from("<I", d, 40)[0] != 40:
        sys.exit(name + ": not shader model 5.1")
    used = {0: set(), 2: set(), 3: set()}  # D3D_SHADER_INPUT_TYPE: uniform buffer, texture, sampler
    for k in range(count):
        text, kind, _, _, _, reg, n, _, space, _ = struct.unpack_from("<10I", d, at + 40 * k)
        what = "%s: %s" % (name, d[text:d.index(b"\0", text)].decode())
        if kind not in used or n != 1:
            sys.exit(what + " is not one uniform buffer, texture or sampler")
        want = (0 if vertex else 2) + (kind == 0)
        if space != want:
            sys.exit("%s is in register space %d, not %d" % (what, space, want))
        used[kind].add(reg)
    if not used[3] <= used[2]:
        sys.exit("%s: samplers %s with textures %s: each goes with the texture of its number" % (name, sorted(used[3]), sorted(used[2])))
    got = tuple(max(u) + 1 if u else 0 for u in (used[2], used[0]))
    if got != (samplers, uniforms):
        sys.exit("%s: %d samplers and %d uniform buffers, but its SPIR-V has %d and %d" % ((name,) + got + (samplers, uniforms)))
    if vertex:
        inputs = {k: v for k, v in dxbc_signature(name, code, b"ISGN").items() if not k[0].startswith("SV_")}
        want = {("TEXCOORD", k): v for k, v in spirv_inputs(words).items()}
        if set(inputs) != {("TEXCOORD", k) for k in range(len(inputs))} or not set(want) <= set(inputs):
            sys.exit("%s: vertex inputs %s, but its SPIR-V has %s" % (name, sorted(inputs), sorted(want)))
        for k, (kind, _, mask, read) in inputs.items():
            # DXC leaves out the inputs a shader does not read, fxc declares them all the same
            if (kind, bin(mask).count("1")) != want[k] if k in want else read:
                sys.exit("%s: vertex input %s%d is another in its SPIR-V" % ((name,) + k))


def check_pair(vs, ps, vs_code, ps_code):
    """stops unless what a pixel shader reads comes out of the vertex shader in the same registers (Direct3D 12
    makes no pipeline of them otherwise)"""
    made = dxbc_signature(vs, vs_code, b"OSGN")
    for k, (kind, reg, mask, _) in dxbc_signature(ps, ps_code, b"ISGN").items():
        have = made.get(k)
        if not have or have[:2] != (kind, reg) or mask & ~have[2]:
            sys.exit("%s takes %s%d from %s as %s, which gives %s" % (ps, k[0], k[1], vs, (kind, reg, mask), have and have[:3]))


def d3d12_inc(fxc, spirv):
    """compiles the SDL GPU shaders for Direct3D 12 and checks them against the SPIR-V include file's text"""
    entries = {m[0]: (m[1] == "true", int(m[2]), int(m[3])) for m in
               re.findall(r'^    \{"(\w+)", "\w+", (true|false), \w+, sizeof \w+, (\d+), (\d+)\},$', spirv, re.M)}
    codes = {}
    for source in ("gpu.hlsl", "present.hlsl"):
        for struct_name, body in re.findall(r"struct (\w+) \{(.*?)\};", hlsl_text(source)[0], re.S):
            numbers = [int(n) for n in re.findall(r"\bAT\((\d+),", body)]
            if numbers != list(range(len(numbers))):  # SPIR-V's locations are the order of declaration
                sys.exit("%s: AT() in %s does not count 0, 1, 2...: %s" % (source, struct_name, numbers))
        mine = [s for s in SPIRV if s[1] == source]
        shaders = [(entry, stage + "_5_1", "".join("#define %s 1\n" % d for d in ["SDL_D3D12"] + defines)) for _, _, entry, stage, defines in mine]
        for s, code in zip(mine, fxc_compile(fxc, source, hlsl_text(source)[0], shaders)):
            codes[s[0]] = code
    out = ["// generated by tools/build_shaders.py from runtime/shaders/*.hlsl " + made_with(fxc),
           "// for SDL GPU's Direct3D 12 driver (SDL_GPU_SHADERFORMAT_DXBC); the entry point, stage and numbers of samplers and",
           "// uniform buffers of each are those of k_spirv's entry of the same name (shaders_spirv.inc)",
           '#define GPU_D3D12_SHA256 "%s"' % hlsl_text("gpu.hlsl")[1],
           '#define PRESENT_D3D12_SHA256 "%s"' % hlsl_text("present.hlsl")[1], ""]
    for name, _, _, stage, _ in SPIRV:
        vertex, samplers, uniforms = entries[name]
        words = [int(w, 16) for w in re.findall("0x[0-9A-F]+", re.search(r"k_spv_%s\[\] = \{(.*?)\};" % name, spirv, re.S).group(1))]
        check_d3d12(name, vertex, codes[name], samplers, uniforms, words)
        if stage == "ps":
            for vs in PAIRS[name]:
                check_pair(vs, name, codes[vs], codes[name])
        out.append(c_bytes("k_d3d12_" + name, codes[name]))
    out.append("")
    out.append("struct D3d12Shader { const char* name; const unsigned char* code; size_t size; };")
    out.append("static const D3d12Shader k_d3d12[] = {\n%s\n};" %
               "\n".join('    {"%s", k_d3d12_%s, sizeof k_d3d12_%s},' % (s[0], s[0], s[0]) for s in SPIRV))
    return "\n".join(out) + "\n"


def dxbc_stale(path, kind, set_name, name):
    """without fxc: why a committed DXBC file (kind: DXBC or D3D12) does not fit its HLSL, or None when it does"""
    if not os.path.isfile(path):
        return "missing"
    m = re.search(r'#define %s_%s_SHA256 "([0-9a-f]{64})"' % (set_name.upper(), kind), open(path, encoding="utf-8").read())
    return None if m and m.group(1) == hlsl_text(name)[1] else "made from other HLSL"


def spirv_inc(dxc):
    """compiles the SDL GPU shaders for Vulkan with DXC and returns the include file"""
    version = subprocess.run([dxc, "--version"], capture_output=True, text=True).stdout.strip().splitlines()
    out = ["// generated by tools/build_shaders.py from runtime/shaders/*.hlsl - do not edit",
           "// (%s)" % (version[0] if version else "dxc"), ""]
    table = []
    with tempfile.TemporaryDirectory() as tmp:
        for name, src, entry, stage, defines in SPIRV:
            spv = os.path.join(tmp, name + ".spv")
            # -HV 2018: vector && / || work per component, as with FXC, which compiles the same text for Direct3D 11
            cmd = [dxc, "-spirv", "-fspv-target-env=vulkan1.0", "-fvk-use-dx-layout", "-HV", "2018", "-O3", "-T", stage + "_6_0",
                   "-E", entry, "-Fo", spv, os.path.join(SHADERS, src)]
            for d in defines:
                cmd[1:1] = ["-D", d]
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode != 0:
                sys.exit("%s (%s %s): %s" % (name, src, entry, (r.stderr or r.stdout).strip()))
            code = open(spv, "rb").read()
            words = struct.unpack("<%dI" % (len(code) // 4), code)
            body = ",\n".join("    " + ", ".join("0x%08X" % w for w in words[i:i + 8]) for i in range(0, len(words), 8))
            samplers, uniforms = reflect(name, stage, words)
            out.append("static const u32 k_spv_%s[] = {\n%s\n};" % (name, body))
            table.append('    {"%s", "%s", %s, k_spv_%s, sizeof k_spv_%s, %d, %d},' %
                         (name, entry, "true" if stage == "vs" else "false", name, name, samplers, uniforms))
    out.append("")
    out.append("// samplers: texture slots 0..n-1 (unused ones in between included); uniforms: uniform buffer slots")
    out.append("struct SpirvShader { const char* name; const char* entry; bool vertex; const u32* code; size_t size; int samplers, uniforms; };")
    out.append("static const SpirvShader k_spirv[] = {\n%s\n};" % "\n".join(table))
    return "\n".join(out) + "\n"


def kept_spirv(path):
    """the committed SPIR-V include file, when it has the shaders of SPIRV"""
    text = open(path, encoding="utf-8").read() if os.path.isfile(path) else ""
    names = re.findall(r'^    \{"(\w+)", "(\w+)", (true|false),', text, re.M)
    if names != [(name, entry, "true" if stage == "vs" else "false") for name, _, entry, stage, _ in SPIRV]:
        sys.exit("runtime/sdl/shaders_spirv.inc has other shaders than this script: it takes DXC to remake it (set DXC to dxc's path; "
                 "it needs SPIR-V support)")
    return text


def main():
    spirv_path = os.path.join(ROOT, "runtime", "sdl", "shaders_spirv.inc")
    d3d12_path = os.path.join(ROOT, "runtime", "sdl", "shaders_d3d12.inc")
    warnings = []
    keep = os.environ.get("KEEP_SPIRV", "0") not in ("", "0")
    dxc = None if keep else find_dxc()
    spirv = spirv_inc(dxc) if dxc else kept_spirv(spirv_path)
    if not dxc and not keep:
        warnings.append("warning: DXC is not here, so runtime/sdl/shaders_spirv.inc was kept: if the change reaches Vulkan's shaders, "
                        "run tools/build_shaders.py with DXC set to dxc's path (it needs SPIR-V support)")
    files = [(os.path.join(SHADERS, "gpu_hlsl.inc"), hlsl_inc("gpu", "gpu.hlsl")),
             (os.path.join(SHADERS, "present_hlsl.inc"), hlsl_inc("present", "present.hlsl")),
             (spirv_path, spirv)]
    fxc = find_fxc()
    for set_name, name, shaders in DXBC:
        if fxc:
            files.append((os.path.join(SHADERS, set_name + "_dxbc.inc"), dxbc_inc(fxc, set_name, name, shaders)))
        else:
            why = dxbc_stale(os.path.join(SHADERS, set_name + "_dxbc.inc"), "DXBC", set_name, name)
            if why:
                warnings.append("warning: runtime/shaders/%s_dxbc.inc is %s and fxc.exe is not here to remake it: the Windows "
                                "build stops until tools/build_shaders.py runs with the Windows SDK's fxc" % (set_name, why))
    if fxc:
        files.append((d3d12_path, d3d12_inc(fxc, spirv)))
    else:
        why = dxbc_stale(d3d12_path, "D3D12", "gpu", "gpu.hlsl") or dxbc_stale(d3d12_path, "D3D12", "present", "present.hlsl")
        if why:
            warnings.append("warning: runtime/sdl/shaders_d3d12.inc is %s and fxc.exe is not here to remake it: run "
                            "tools/build_shaders.py with the Windows SDK's fxc" % why)
    changed = []
    for path, text in files:
        if write_if_changed(path, text):
            changed.append(os.path.relpath(path, ROOT))
    print("%s, %s; %s" % ("%d SPIR-V shaders" % len(SPIRV) if dxc else "SPIR-V kept",
                                         "%d DXBC shaders" % (sum(len(s) for _, _, s in DXBC) + len(SPIRV)) if fxc else "no fxc: DXBC kept",
                                         ("updated " + ", ".join(changed)) if changed else "nothing changed"))
    for w in warnings:
        print(w)


if __name__ == "__main__":
    main()
