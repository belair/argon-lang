#!/usr/bin/env python3
"""Generate the first 9,000,000 digits after pi's decimal point."""
import argparse
from pathlib import Path
import mpmath

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output", required=True)
    args = parser.parse_args()
    digits_needed = 9_000_000
    mpmath.mp.dps = digits_needed + 20
    decimal = mpmath.nstr(mpmath.mp.pi, n=digits_needed + 1, strip_zeros=False)
    digits = decimal.partition(".")[2][:digits_needed]
    if len(digits) != digits_needed or not digits.isdigit():
        raise RuntimeError(f"pi digit generator produced {len(digits)} digits")
    path = Path(args.output)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(digits, encoding="ascii")
    print(f"Wrote {len(digits):,} decimal digits to {path}")

if __name__ == "__main__":
    main()
