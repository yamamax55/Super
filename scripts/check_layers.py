"""Check the include directions of src/ (docs/detail-build-test.md sections 0 and 4.1; the information wall of AGENTS.md section 1).

Exit 0 when there is no violation, 1 otherwise. Usage: python3 scripts/check_layers.py
"""
import pathlib
import posixpath
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent
src = root / "src"
LOGIC = {"core", "ontology", "model", "world", "observe", "belief", "books", "sim", "headless"}
LAYERS = LOGIC | {"platform", "ui", "vendor"}
# (from layer, forbidden include prefix, allowed exceptions)
RULES = [
    ("belief", "world/", {"world/public.h"}),
    ("ui", "world/", {"world/public.h"}),
    ("model", "world/", set()), ("model", "belief/", set()), ("model", "ui/", set()), ("model", "sim/", set()),
    ("world", "observe/", set()), ("world", "belief/", set()), ("world", "sim/", set()), ("world", "ui/", set()),
    ("ontology", "belief/", set()), ("ontology", "world/", set()),
    ("core", "world/", set()), ("core", "belief/", set()), ("core", "model/", set()), ("core", "sim/", set()),
    ("ui", "sim/", {"sim/public.h", "sim/autoplay.h"}),
    ("belief", "sim/", set()),
    # books/ reads the record and the goals only; the world does not read the books (tasks/m1-books).
    ("books", "world/", set()), ("books", "sim/", set()), ("books", "belief/", set()), ("world", "books/", set()),
    # The world's seed and the draws stay in world/ and sim/ (docs/detail-world-model.md 3.5): the screens do not draw.
    ("ui", "core/rng.h", set()),
    # observe/record.h reaches world/state.h and world/true_params.h through world/day.h: only sim/ may include it.
    ("belief", "observe/record.h", set()), ("ui", "observe/record.h", set()),
]
# Only these files of observe/ may read the true world's state (docs/detail-observation-belief.md section 1).
OBSERVE_WORLD_READERS = {"observe/record.h", "observe/record.cpp"}
WINDOWS = re.compile(r"^(windows|d3d11|dxgi|wrl/|imgui|implot|vendor/imgui|vendor/implot|vendor/directxtk)", re.I)
inc = re.compile(r'^\s*#\s*include\s*([<"])([^">]+)[">]')
problems, files = [], 0
for path in sorted(src.rglob("*")):
    if path.suffix not in (".h", ".cpp") or "vendor" in path.relative_to(src).parts[:1]:
        continue
    files += 1
    layer = path.relative_to(src).parts[0] if len(path.relative_to(src).parts) > 1 else "root"
    if layer not in LAYERS and layer != "root":
        problems.append(f"{path.relative_to(root)}: unknown layer '{layer}'")
        continue
    for n, line in enumerate(path.read_text(encoding="utf-8-sig").splitlines(), 1):
        m = inc.match(line)
        if not m:
            continue
        # Relative paths are resolved against the including file's folder, then made relative to src/ ("../world/x.h"). A ".."
        # in the middle is read against src/ too, where the compiler looks next: "belief/../world/state.h" is "world/state.h".
        target = m.group(2)
        if ".." in target.split("/"):
            target = posixpath.normpath(target)
        if target.startswith("."):
            resolved = (path.parent / target).resolve()
            try:
                target = resolved.relative_to(src.resolve()).as_posix()
            except ValueError:
                pass
        rel = path.relative_to(src).as_posix()
        if layer == "observe" and target.startswith("world/") and target != "world/public.h" and rel not in OBSERVE_WORLD_READERS:
            problems.append(f"{path.relative_to(root)}:{n}: observe -> {target}: only observe/record.* may read the true world")
        for frm, prefix, allowed in RULES:
            if layer == frm and target.startswith(prefix) and target not in allowed:
                problems.append(f"{path.relative_to(root)}:{n}: {layer} -> {target}: '{frm}/' must not include '{prefix}'")
        if layer in LOGIC and (WINDOWS.match(target) or target.startswith("platform/")):
            problems.append(f"{path.relative_to(root)}:{n}: {layer} -> {target}: logic layers use standard C++ only")
for p in problems:
    print(p)
print(f"check_layers: {files} file(s), {len(problems)} violation(s)")
sys.exit(1 if problems else 0)
