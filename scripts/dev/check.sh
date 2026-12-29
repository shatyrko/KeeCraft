#!/usr/bin/env bash
# Checks the source without building it: layout, risky code, names, licenses and packaging files.
# Usage: ./scripts/dev/check.sh [<commit to compare with>]
set -uo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/../.."
base="${1:-}"
failed=0
check() {
    local name="$1"
    shift
    if "$@"; then echo "OK    $name"; else echo "FAIL  $name" >&2; failed=1; fi
}

if [[ -z "$base" ]] || ! git rev-parse --verify --quiet "$base^{commit}" >/dev/null; then
    base="$(git rev-parse --verify --quiet HEAD~1 || git rev-parse HEAD)"
fi

none_found() { ! git grep -nI "$@"; }
scripts_parse() { local f; for f in scripts/dev/*.sh; do bash -n "$f" || return 1; done; }

licenses() {
    python3 - <<'PY'
import fnmatch, re, subprocess, sys

files = subprocess.check_output(["git", "ls-files"], text=True).split("\n")
patterns = []
for block in re.split(r"\n(?=Files:)", open("COPYING", encoding="utf-8").read())[1:]:
    for field in ("Copyright:", "License:"):
        if field not in block:
            sys.exit(f"COPYING: no {field} in the part about {block.split()[1]}")
    patterns += re.split(r"\n\S", block[6:])[0].split()
bad = []
for f in files:
    if f.startswith(("src/gui2/", "share/icons/", "share/iconlibrary/")) and f.endswith((".svg", ".png", ".webp", ".ttf")):
        if not any(fnmatch.fnmatch(f, p) for p in patterns):
            bad.append(f"{f}: not listed in COPYING")
    if re.match(r"src/gui2/.*\.(cpp|h)$", f) and "Copyright (C)" not in open(f, encoding="utf-8").read(1500):
        bad.append(f"{f}: no copyright notice")
print("\n".join(bad), end="\n" if bad else "")
sys.exit(bool(bad))
PY
}

check "layout of the code" clang-format --dry-run --Werror src/gui2/*.cpp src/gui2/*.h
check "risky code" ./scripts/dev/security-hygiene.sh --base "$base"
check "licenses" licenses
check "no old app name on screen" none_found -E '(tr|QStringLiteral)\("[^"]*(— KeePass|KeePassWM)"' -- src
check "KeeCraft is not the name any more" none_found -i -E 'keecraft' -- src share README.md COPYING CMakeLists.txt .github
check "no home folders" none_found -E '/home/[a-z][a-z0-9_-]+/' -- src/gui2 share scripts README.md ':!share/translations' ':!share/wizard'
check "shell scripts" scripts_parse
check "no whitespace errors" git diff --check "$base"
check "store description" xmllint --noout share/linux/io.github.shatyrko.KeeWarden.appdata.xml
exit "$failed"
