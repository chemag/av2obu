#!/usr/bin/env python3

# SPDX-FileCopyrightText: Copyright (c) 2026 Meta Platforms, Inc.
# SPDX-License-Identifier: BSD-3-Clause

"""Extract the payload (without the 8-byte box header) of the first ISOBMFF
box of a given type. A naive search: good enough for small test files."""

import sys


def main(argv):
    if len(argv) != 4:
        print(f"usage: {argv[0]} <box-type> <infile> <outfile>")
        return 1
    box_type, infile, outfile = argv[1].encode(), argv[2], argv[3]
    data = open(infile, "rb").read()
    pos = data.find(box_type)
    if pos < 4:
        print(f"error: no {argv[1]} box in {infile}")
        return 1
    size = int.from_bytes(data[pos - 4:pos], "big")
    with open(outfile, "wb") as fout:
        fout.write(data[pos + 4:pos - 4 + size])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
