"""Read selected loose-file inputs from classic Shadow of Chernobyl archives.

Only caller-supplied names are returned. Archive entries never supply disk paths.
The index follows xrCore/LzHuf.cpp and xr_archive_index_record.h. Only uncompressed
members are needed for the original retail XML and script files.
"""
from bisect import bisect_right
from functools import lru_cache
import os
import struct
import zlib

ARCHIVES = tuple('gamedata.db' + suffix for suffix in '0123456789abcd')
# Bounds for classic retail indices and the small XML/script inputs only.
MAX_INDEX = 8 * 1024 * 1024
MAX_MEMBER = 4 * 1024 * 1024


def _random_bytes(seed):
    while True:
        seed = (0x08088405 * seed + 1) & 0xFFFFFFFF
        yield seed >> 24


@lru_cache(maxsize=2)
def _alphabet(rounds, seed):
    table = list(range(256))
    rng = _random_bytes(seed)
    for _ in range(rounds):
        a, b = next(rng), next(rng)
        while a == b:
            b = next(rng)
        table[a], table[b] = table[b], table[a]
    return bytes(table.index(i) for i in range(256))


def _index_payload(block):
    # The Russian and international retail builds use different index tables
    # (xr_3da/trivial_encryptor.h). A decoded frame starts with its byte count.
    if len(block) < 5:
        raise ValueError('truncated directory frame')
    for rounds, table_seed, stream_seed in ((2048, 20091958, 20031955),
                                             (1024, 6011979, 24031979)):
        table = _alphabet(rounds, table_seed)
        rng = _random_bytes(stream_seed)
        size = int.from_bytes(bytes(table[x ^ next(rng)] for x in block[:4]), 'little')
        if 16 <= size <= MAX_INDEX:
            data = bytes(table[x ^ next(rng)] for x in block[4:])
            yield data, size


# LZHUF encodes the upper six distance bits with a static prefix code.
def _position_codes():
    codes = []
    for value, width in enumerate([3] + [4]*3 + [5]*8 + [6]*12 + [7]*24 + [8]*16):
        codes.extend([(value << 6, width)] * (1 << (8 - width)))
    return codes


_POSITIONS = _position_codes()
_SYMBOLS = 314  # 256 literals, lengths 3..60
_NODES = 2 * _SYMBOLS - 1
_ROOT = _NODES - 1


def _tree(leaves):
    """Build the frequency-ordered Huffman tree, retaining stable tie order."""
    freq, child = map(list, zip(*leaves))
    parent = [0] * (_NODES + _SYMBOLS)
    for first in range(0, _ROOT, 2):
        total = freq[first] + freq[first + 1]
        slot = bisect_right(freq, total)
        freq.insert(slot, total)
        child.insert(slot, first)
    for i, item in enumerate(child):
        parent[item] = i
        if item < _NODES:
            parent[item + 1] = i
    freq.append(0xFFFF)
    return freq, child, parent


def _lzhuf(data, size):
    freq, child, parent = _tree((1, _NODES + i) for i in range(_SYMBOLS))
    # The initial 4 KiB history contains 4036 spaces and 60 zero bytes.
    result = bytearray(b' ' * 4036)
    bit = 0
    limit = 8 * len(data)
    end = len(result) + size
    while len(result) < end:
        symbol = child[_ROOT]
        while symbol < _NODES:
            if bit >= limit:
                raise ValueError('truncated Huffman symbol')
            direction = (data[bit >> 3] >> (7 - (bit & 7))) & 1
            symbol = child[symbol + direction]
            bit += 1

        # X-Ray rebuilds at 0x4000, unlike many other LZHUF implementations.
        if freq[_ROOT] == 0x4000:
            freq, child, parent = _tree(((f + 1) // 2, item)
                                        for f, item in zip(freq, child) if item >= _NODES)
        node = parent[symbol]
        while True:
            weight = freq[node] + 1
            freq[node] = weight
            if weight > freq[node + 1]:
                last = bisect_right(freq, weight - 1, node + 1) - 1
                freq[node], freq[last] = freq[last], weight
                a, b = child[node], child[last]
                child[node], child[last] = b, a
                parent[a], parent[b] = last, node
                if a < _NODES:
                    parent[a + 1] = last
                if b < _NODES:
                    parent[b + 1] = node
                node = last
            node = parent[node]
            if not node:
                break

        value = symbol - _NODES
        if value < 256:
            result.append(value)
            continue
        if bit + 8 > limit:
            raise ValueError('truncated distance')
        pos = bit >> 3
        word = int.from_bytes(data[pos:pos + 3].ljust(3, b'\0'), 'big') << (bit & 7)
        high, width = _POSITIONS[(word >> 16) & 255]
        distance = high + ((word >> (18 - width)) & 63) + 1
        bit += width + 6
        length = value - 253
        if bit > limit or len(result) + length > end:
            raise ValueError('invalid index match')
        for _ in range(length):
            result.append(result[-distance] if distance <= len(result) else 0)
    return result[4036:]


def _records(index, start, stop, wanted):
    pos = 0
    chosen = {}
    while pos < len(index):
        if len(index) - pos < 2:
            raise ValueError('truncated record size')
        length = struct.unpack_from('<H', index, pos)[0]
        end = pos + 2 + length
        if not 16 <= length < 1024 or end > len(index):
            raise ValueError('invalid directory record')
        real, stored, crc = struct.unpack_from('<III', index, pos + 2)
        offset = struct.unpack_from('<I', index, end - 4)[0]
        if stored and not (start <= offset <= stop - stored):
            raise ValueError('member outside the data chunk')
        name = bytes(index[pos + 14:end - 4]).lower().replace(b'\\', b'/')
        if name in wanted:
            if name in chosen:
                raise ValueError(f'duplicate entry {name!r}')
            chosen[name] = offset, stored, real, crc
        pos = end
    return chosen


def _read_exact(stream, count):
    data = stream.read(count)
    if len(data) != count:
        raise ValueError('unexpected end of archive')
    return data


def _directory(stream, wanted):
    size = os.fstat(stream.fileno()).st_size
    region = block = None
    while stream.tell() < size:
        tag, count = struct.unpack('<II', _read_exact(stream, 8))
        start = stream.tell()
        end = start + count
        if end > size:
            raise ValueError('chunk extends past end of archive')
        if tag == 0:
            if region is not None:
                raise ValueError('multiple data chunks')
            region = start, end
        elif tag in (1, 0x80000001):
            if block is not None or not 1 <= count <= MAX_INDEX:
                raise ValueError('invalid directory chunk')
            compressed = tag == 0x80000001
            block = _read_exact(stream, count)
        stream.seek(end)
    if region is None or block is None:
        raise ValueError('missing data or directory chunk')
    if not compressed:
        return _records(block, *region, wanted)

    problem = 'unknown format'
    for data, length in _index_payload(block):
        try:
            return _records(_lzhuf(data, length), *region, wanted)
        except ValueError as exc:
            problem = str(exc)
    raise ValueError(f'unsupported or damaged SoC directory ({problem})')


def find_archives(folder):
    files = {f.name.lower(): f for f in folder.iterdir() if f.is_file()}
    return [files[name] for name in reversed(ARCHIVES) if name in files]


def read_inputs(archives, names):
    """Newest patch wins. Seek directly to requested entries, ignoring unrelated data."""
    wanted = {name.lower().encode('ascii'): name for name in names}
    found = {}
    for archive in archives:
        try:
            with archive.open('rb') as stream:
                for key, (offset, stored, real, crc) in _directory(stream, wanted).items():
                    name = wanted.pop(key)
                    if not 0 < real <= MAX_MEMBER:
                        raise ValueError(f'invalid size for {name}')
                    # Original retail XML and script files are stored verbatim.
                    if stored != real:
                        raise ValueError(f'{name} uses member compression. Use unpacked input instead.')
                    stream.seek(offset)
                    data = _read_exact(stream, stored)
                    if zlib.crc32(data) != crc:
                        raise ValueError(f'CRC mismatch for {name}')
                    found[name] = (archive.name, data)
        except ValueError as exc:
            raise ValueError(f'{archive.name}: {exc}') from exc
        if not wanted:
            return found
    raise ValueError('Missing game files: ' + ', '.join(sorted(wanted.values())))
