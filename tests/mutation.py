#!/usr/bin/env python3
"""Mutační test: ověří, že testy odhalí typické chyby v assembleru.

Do kopie zdrojáků postupně zanese jednu chybu (špatný skok, zapomenutá
instrukce, čtení přes konec stránky, porušení ABI...) a pro každou
očekává, že `make test` selže - chybou testu, pádem (SIGSEGV na hlídací
stránce) nebo vypršením času. Mutant, který přežije, je díra v testech.

Použití: python3 tests/mutation.py
"""

import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent

# (soubor, původní text - nahradí se první výskyt, chybný text, popis)
MUTANTS = [
    ("src/string.asm", "shr     edx, cl                 ; zahodit bajty před s", "nop",
     "strlen nezahodí bajty před začátkem řetězce"),
    ("src/string.asm", "cmp     eax, 4096 - 16", "cmp     eax, 4096 - 8",
     "strcmp čte přes konec stránky"),
    ("src/string.asm", "jae     .notfound", "ja      .notfound",
     "memchr najde bajt těsně za koncem oblasti"),
    ("src/string.asm", "shl     r8d, cl", "nop", "memchr: posunuté pozice v prvním bloku"),
    ("src/string.asm", "vpbroadcastb ymm0, xmm0", "vpbroadcastw ymm0, xmm0",
     "memchr AVX2 hledá dvojici bajtů"),
    ("src/memory.asm", "movdqu  [r8], xmm1", "nop", "memcpy nezkopíruje konec"),
    ("src/memory.asm", "mov     [rdi + rdx - 8], r8", "mov     [rdi + rdx - 7], r8",
     "memcpy zapíše bajt za cíl"),
    ("src/memory.asm", "movzx   eax, sil", "movzx   eax, si", "memset použije víc než spodní bajt"),
    ("src/sum.asm", "psrad   xmm3, 31", "psrld   xmm3, 31", "SSE2 součet špatně rozšíří záporná čísla"),
    ("src/sum.asm", "vpmovsxdq ymm3, [rdi + 16]", "vpmovzxdq ymm3, [rdi + 16]",
     "AVX2 součet rozšíří bez znaménka"),
    ("src/sum.asm", "and     esi, 3", "and     esi, 1", "SSE2 součet zapomene část zbytku"),
    ("src/qsort.asm", "mov     [rsi], rax", "mov     [rsi], rdx", "quicksort: vadná výměna"),
    ("src/qsort.asm", "push    r13", "sub     rsp, 8", "quicksort nezachová R13 (ABI)"),
    ("src/conv.asm", "shr     rdx, 3                  ; q = n / 10", "shr     rdx, 2",
     "itoa dělí špatnou konstantou"),
    ("src/conv.asm", "add     r9, r8", "nop", "atoi neumí INT64_MIN"),
    ("src/conv.asm", "cmp     al, 4", "cmp     al, 3", "atoi nepřeskočí CR"),
    ("src/crc32.asm", "crc32   eax, byte [rsi]", "crc32   eax, byte [rsi + 1]",
     "CRC instrukcí čte posunutě"),
    ("src/crc32.asm", "%define POLY_CRC32C 0x82F63B78", "%define POLY_CRC32C 0x82F63B79",
     "CRC tabulka se špatným polynomem"),
    # (bit 6 místo 5 by nestačil - na některých CPU je nastavený taky)
    ("src/cpu.asm", "cmp     eax, 6", "cmp     eax, 7", "detekce AVX2 špatně čte XCR0"),
]


def main() -> int:
    survivors = 0
    with tempfile.TemporaryDirectory() as tmp:
        work = pathlib.Path(tmp)
        for n, (rel, before, after, what) in enumerate(MUTANTS, start=1):
            for item in ("src", "include", "ref", "tests"):
                shutil.rmtree(work / item, ignore_errors=True)
                shutil.copytree(ROOT / item, work / item)
            shutil.copy(ROOT / "Makefile", work / "Makefile")
            shutil.rmtree(work / "build", ignore_errors=True)

            path = work / rel
            text = path.read_text(encoding="utf-8")
            if before not in text:
                print(f"ERROR #{n}: '{before}' not found in {rel}")
                return 2
            path.write_text(text.replace(before, after, 1), encoding="utf-8")

            try:
                res = subprocess.run(["make", "-s", "-C", str(work), "test"],
                                     capture_output=True, text=True, encoding="utf-8",
                                     errors="replace", timeout=300)
                caught = res.returncode != 0
                how = "tests failed" if caught else ""
                if caught and "FAIL" not in res.stdout + res.stderr:
                    how = f"crashed (exit {res.returncode})"
            except subprocess.TimeoutExpired:
                caught, how = True, "timeout"
            if not (work / "build" / "test_runner").exists():
                print(f"ERROR #{n}: mutant does not build - fix the mutation, not the tests")
                return 2
            if caught:
                print(f"killed   #{n:2} {what} - {how}")
            else:
                survivors += 1
                print(f"SURVIVED #{n:2} {what} ({rel}: {before} -> {after})")

    print(f"\n{len(MUTANTS) - survivors}/{len(MUTANTS)} mutants killed")
    return 1 if survivors else 0


if __name__ == "__main__":
    sys.exit(main())
