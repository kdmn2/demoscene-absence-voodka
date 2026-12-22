"""The packed archive must appear byte for byte inside the 1996 VOODKA.EXE."""
import sys

archive, original = (open(path, "rb").read() for path in sys.argv[1:3])
offset = original.find(archive)
print(f"{len(archive)} bytes, found at offset {offset}")
sys.exit(offset < 0)
