# Copyright (C) 2026 iceman50
"""Generate build-local metadata without writing into the shared source tree."""
import argparse
import os
from pathlib import Path
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kind", choices=("revision", "build-number", "help"))
    parser.add_argument("root", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reuse", action="store_true",
                        help="build-number: write the current number without taking the next one")
    args = parser.parse_args()
    root = args.root.resolve()
    output = args.output.resolve()
    output.parent.mkdir(parents=True, exist_ok=True)
    sys.path[:0] = [str(root), str(root / "dcpp"), str(root / "help")]
    os.chdir(root)
    if args.kind == "revision":
        from gen_rev_id import get_rev_id
        text = '#define DCPP_REVISION "%s"\n' % get_rev_id(None)
        # A no-op build must not relink just because Git was queried again.
        if not output.exists() or output.read_text(encoding="utf-8") != text:
            output.write_text(text, encoding="utf-8")
    elif args.kind == "build-number":
        # The counter is the one the SCons build takes its numbers from (build-number.txt at the root), so
        # a build here and a build there number one sequence. An application build takes the next number; the
        # test programs reuse the current one, so building them does not renumber or relink anything.
        from gen_build_number import next_build_number, version_string
        # NOX_BUILD_NUMBER is for one version in several builds (the packages of linux/tools/package-all.py): whoever runs them
        # has taken the number.
        counter = root / "build-number.txt"
        given = os.environ.get("NOX_BUILD_NUMBER")
        if given and not args.reuse:
            number = int(given)
        elif args.reuse:
            number = int(counter.read_text(encoding="ascii").strip()) if counter.exists() else 0
        else:
            number = next_build_number(counter)
        text = ('#define DCPP_BUILD_NUMBER %d\n#define DCPP_VERSION "%s"\n'
                % (number, version_string(root / "dcpp" / "core" / "version-number.h", number)))
        if not output.exists() or output.read_text(encoding="ascii") != text:
            output.write_text(text, encoding="ascii")
    else:
        from gen_cshelp import gen_cshelp
        sources = sorted(path for path in (root / "help").glob("*.html")
                         if path.name not in ("changelog.html", "compile.html", "fdl.html"))
        temporary = output.with_suffix(".tmp")
        try:
            gen_cshelp([temporary], sources)
            if not output.exists() or output.read_bytes() != temporary.read_bytes():
                temporary.replace(output)
        finally:
            temporary.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
