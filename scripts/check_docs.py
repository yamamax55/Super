"""Check the Markdown files: no control characters (other than tab and newline), no lone CR, and relative links that resolve.

Usage: python scripts/check_docs.py [root]   (exit 0: clean, 1: problems listed)
"""
import pathlib
import re
import sys

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
link = re.compile(r"\]\(([^)\s]+)\)")
problems = []
for path in sorted(root.rglob("*.md")):
    if any(part in (".git", "work", "outputs") for part in path.relative_to(root).parts):
        continue
    rel = path.relative_to(root).as_posix()
    data = path.read_bytes()
    try:
        text = data.decode("utf-8-sig")
    except UnicodeDecodeError as e:
        problems.append(f"{rel}: not UTF-8 ({e})")
        continue
    for n, line in enumerate(text.split("\n"), 1):
        body = line[:-1] if line.endswith("\r") else line
        if "\r" in body:
            problems.append(f"{rel}:{n}: lone CR")
        if any(ord(c) < 0x20 and c != "\t" for c in body):
            problems.append(f"{rel}:{n}: control character")
        # Text in inline code (`...`) is not a link: C++ such as `operator[](idx)` would look like one.
        for target in link.findall(re.sub(r"`[^`]*`", "", body)):
            if re.match(r"^[a-z]+:", target) or target.startswith("#"):
                continue
            file_part = target.split("#", 1)[0]
            if file_part and not (path.parent / file_part).exists():
                problems.append(f"{rel}:{n}: broken link {target}")
for p in problems:
    print(p)
print(f"checked docs under {root}: {len(problems)} problem(s)")
sys.exit(1 if problems else 0)
