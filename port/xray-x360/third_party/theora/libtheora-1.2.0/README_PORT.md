# Pinned Theora decoder source

Unmodified upstream libtheora1.2.0 scalar decoder and legacy API wrappers.
Only13C translation units, associated public/internal headers, original source
list and notices are included; encoder and assembly implementations, sample
media and binaries are excluded. This is not the full upstream distribution.
Existing libogg1.3.6 headers/library are a separate dependency, not duplicated.

Source URL/archive checksum and every imported byte hash: UPSTREAM_SOURCE.json.
Retain COPYING/LICENSE notices/disclaimers in source and distributed binary
documentation; no Xiph contributor endorsement is implied. No SDK/game assets
or user reference files are imported. Read README.md for upstream information.

Source candidates passed real Core/windowed-FS decoding of original files on
Xbox360/Xenia and Windows, with exact full YUV plane agreement against original
Windows codec libraries. This is a decoder foundation, not CTexture movie
control/upload/GPU or full single-player acceptance. Reproduction scripts and
actual scoped evidence are in the outer scripts/port and reports/port streams.
Upstream whitespace is retained verbatim for hash provenance; only this
dependency's original upstream files disable Git whitespace error checks.
Owned port code continues to use ordinary whitespace checks.
