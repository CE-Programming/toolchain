"""Check the linked ELF and packaged Flash App without a ROM."""

from pathlib import Path
import struct
import sys


PT_LOAD = 1
SHT_NOBITS = 8
DATA_RAM = 0xD052C6
CURSOR_RAM = 0xE30800


def u24(data, offset):
    return int.from_bytes(data[offset:offset + 3], "little")


def check_layout(elf, app, variant):
    # ELF32 program and section headers.
    phoff, shoff = struct.unpack_from("<II", elf, 28)
    phsize, phnum, shsize, shnum = struct.unpack_from("<4H", elf, 42)
    sections = (struct.unpack_from("<6I", elf, shoff + i * shsize) for i in range(shnum))
    if not any(kind == SHT_NOBITS and size > 8192 for _, kind, _, _, _, size in sections):
        raise ValueError("Missing large BSS in test fixture")

    # The CRT copies .data and os_RunPrgm copies its own helper on demand.
    metadata = app[0x14E:]
    if metadata[:3] != b"eZ8" or metadata[0x15:0x1B] != bytes(6):
        raise ValueError("Invalid app header or unexpected TI-OS startup copy")

    # Apply the app relocations at the ELF link base (zero) to compare the
    # actual packaged image against the original bytes of each load segment.
    start = u24(metadata, 0x12)
    image = bytearray(metadata[start:-(4 + 256)])  # Exclude signature field.
    targets = set()
    for pos in range(0x2A, start, 6):
        hole = u24(metadata, pos)
        if image[hole:hole + 3] != b"\xff" * 3:
            raise ValueError(f"Invalid relocation at {hole:#x}")
        image[hole:hole + 3] = metadata[pos + 3:pos + 6]
        targets.add(u24(metadata, pos + 3))

    sizes = {}
    end = 0
    for i in range(phnum):
        kind, offset, vma, lma, filesz, memsz = struct.unpack_from("<6I", elf, phoff + i * phsize)
        if kind != PT_LOAD or not memsz:
            continue
        if memsz != filesz:
            raise ValueError(f"PT_LOAD at {vma:#x} includes {memsz - filesz} zero-fill bytes")
        if image[lma:lma + filesz] != elf[offset:offset + filesz]:
            raise ValueError(f"Packaged bytes differ from ELF at {lma:#x}")
        if vma in (DATA_RAM, CURSOR_RAM) and lma not in targets:
            raise ValueError(f"Missing Flash source relocation for {vma:#x}")
        sizes[vma] = filesz
        end = max(end, lma + filesz)

    if len(image) != end:
        raise ValueError(f"Expected {end} image bytes, got {len(image)}")
    runprgm = variant == "--runprgm"
    if (CURSOR_RAM in sizes) != runprgm:
        raise ValueError("Unexpected or missing os_RunPrgm helper")
    data_size = sizes.get(DATA_RAM, 0)
    if runprgm:
        if not data_size:
            raise ValueError("Missing initialized data in RUNAPP")
    elif data_size != int(variant):
        raise ValueError(f"Expected {variant} .data bytes, got {data_size}")


if __name__ == "__main__":
    obj, app, variant = sys.argv[1:]
    try:
        check_layout(Path(obj).read_bytes(), Path(app).read_bytes(), variant)
    except ValueError as error:
        sys.exit(f"{app}: {error}")
    print(f"[pass] {app} Flash App layout")
