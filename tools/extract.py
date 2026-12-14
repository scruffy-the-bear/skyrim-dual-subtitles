"""Extract files from a BSA: extract.py <archive.bsa> <outdir> <substring>..."""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bsa import BSA  # noqa: E402

if __name__ == "__main__":
    arc, outdir, pats = sys.argv[1], sys.argv[2], [p.lower() for p in sys.argv[3:]]
    b = BSA(arc)
    for n in b.names():
        if any(p in n for p in pats):
            dst = os.path.join(outdir, *n.split("\\"))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with open(dst, "wb") as f:
                f.write(b.read(n))
            print(dst)
