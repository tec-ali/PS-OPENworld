#!/usr/bin/env python3
"""Writes the GP4 project file that PkgTool uses to build the fake PKG.

usage: make_gp4.py <content_id> <output.gp4> <file> [<file> ...]
All file paths are relative to the directory of the gp4 file.
"""
import sys
from xml.sax.saxutils import quoteattr


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 1
    content_id, out, files = sys.argv[1], sys.argv[2], sorted(set(sys.argv[3:]))

    tree = {}
    for f in files:
        node = tree
        for part in f.split("/")[:-1]:
            node = node.setdefault(part, {})

    def dirs(node, indent):
        lines = []
        for name in sorted(node):
            pad = "  " * indent
            if node[name]:
                lines.append(f"{pad}<dir targ_name={quoteattr(name)}>")
                lines += dirs(node[name], indent + 1)
                lines.append(f"{pad}</dir>")
            else:
                lines.append(f"{pad}<dir targ_name={quoteattr(name)} />")
        return lines

    file_lines = [f"    <file targ_path={quoteattr(f)} orig_path={quoteattr(f)} />" for f in files]
    xml = f"""<?xml version="1.0"?>
<psproject xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" fmt="gp4" version="1000">
  <volume>
    <volume_type>pkg_ps4_app</volume_type>
    <volume_id>PS4VOLUME</volume_id>
    <volume_ts>2026-01-01 00:00:00</volume_ts>
    <package content_id="{content_id}" passcode="00000000000000000000000000000000" storage_type="digital50" app_type="full" />
    <chunk_info chunk_count="1" scenario_count="1">
      <chunks>
        <chunk id="0" layer_no="0" label="Chunk #0" />
      </chunks>
      <scenarios default_id="0">
        <scenario id="0" type="sp" initial_chunk_count="1" label="Scenario #0">0</scenario>
      </scenarios>
    </chunk_info>
  </volume>
  <files img_no="0">
{chr(10).join(file_lines)}
  </files>
  <rootdir>
{chr(10).join(dirs(tree, 2))}
  </rootdir>
</psproject>
"""
    with open(out, "w") as fh:
        fh.write(xml)
    return 0


if __name__ == "__main__":
    sys.exit(main())
