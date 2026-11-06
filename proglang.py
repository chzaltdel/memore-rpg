"""Convenience launcher: `python proglang.py` is equivalent to `python -m proglang`."""

import sys

from proglang.loop import main

if __name__ == "__main__":
    sys.exit(main())
