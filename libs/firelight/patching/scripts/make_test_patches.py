# TODO: NEEDS REVIEW
# TODO
# Writes the IPS, UPS, BPS and Star Rod mod patches in test_resources from the two test ROMs there, checks that each
# patch rebuilds its target ROM, and prints the values the patching tests expect
#
#     python libs/firelight/patching/scripts/make_test_patches.py

import argparse
import pathlib
import zlib

GBA_ROM = "goodboy-demo-en.gba"
N64_ROM = "240pSuite.z64"

IPS_EOF = 0x454F46
IPS_MAX_RECORD_SIZE = 0xFFFF
IPS_MIN_RUN = 16

N64_TARGET_SIZE = 0xC00000

BPS_METADATA = b"Firelight patching test"

SOURCE_READ = 0
TARGET_READ = 1
SOURCE_COPY = 2
TARGET_COPY = 3


def crc32(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def le32(value):
    return value.to_bytes(4, "little")


def be32(value):
    return value.to_bytes(4, "big")


# TODO
# The variable-length number shared by UPS and BPS
def encode_number(value):
    out = bytearray()
    while True:
        low = value & 0x7F
        value >>= 7
        if value == 0:
            out.append(0x80 | low)
            return bytes(out)

        out.append(low)
        value -= 1


def decode_number(data, index):
    result = 0
    shift = 1
    while True:
        byte = data[index]
        index += 1
        result += (byte & 0x7F) * shift
        if byte & 0x80:
            return result, index

        shift <<= 7
        result += shift


def byte_at(data, index):
    return data[index] if index < len(data) else 0


# TODO
# Spans where target differs from source, reading past the end of either as zero
def changed_spans(source, target):
    size = max(len(source), len(target))
    spans = []
    index = 0
    while index < size:
        if byte_at(source, index) == byte_at(target, index):
            index += 1
            continue

        start = index
        while index < size and byte_at(source, index) != byte_at(target, index):
            index += 1

        spans.append((start, index))

    return spans


def assert_all_changed(source, target, start, length):
    for index in range(start, start + length):
        assert byte_at(source, index) != target[index], "byte 0x%X is unchanged" % index


#****************
# targets
#****************


# TODO
# The GBA ROM with a new header title (and header checksum), a run of 0xFF, a block longer than one IPS record and a
# line of text near the end
def make_gba_target(source):
    target = bytearray(source)

    target[0xA0:0xAC] = b"FIRELIGHT".ljust(12, b"\0")
    check = 0
    for byte in target[0xA0:0xBD]:
        check = (check - byte) & 0xFF

    target[0xBD] = (check - 0x19) & 0xFF

    target[0x400000:0x402000] = b"\xFF" * 0x2000
    assert_all_changed(source, target, 0x400000, 0x2000)

    for index in range(0x800000, 0x820000):
        target[index] = source[index] ^ 0xA5

    message = b"Patched by the Firelight patching tests"
    message_offset = len(target) - 0x100
    target[message_offset:message_offset + len(message)] = message
    assert_all_changed(source, target, message_offset, len(message))

    return bytes(target)


# TODO
# Builds a BPS patch and its target together, one action at a time
class BpsWriter:
    def __init__(self, source):
        self.source = source
        self.target = bytearray()
        self.actions = bytearray()
        self.action_list = []
        self.source_offset = 0
        self.target_offset = 0

    def _action(self, kind, length):
        self.actions += encode_number(((length - 1) << 2) | kind)
        self.action_list.append((kind, length, 0))

    def _delta(self, delta):
        self.actions += encode_number((abs(delta) << 1) | (1 if delta < 0 else 0))
        kind, length, _ = self.action_list[-1]
        self.action_list[-1] = (kind, length, delta)

    def source_read_to(self, end):
        start = len(self.target)
        assert start < end <= len(self.source)
        self._action(SOURCE_READ, end - start)
        self.target += self.source[start:end]

    def target_read(self, data):
        self._action(TARGET_READ, len(data))
        self.actions += data
        self.target += data

    def source_copy(self, start, length):
        self._action(SOURCE_COPY, length)
        self._delta(start - self.source_offset)
        self.target += self.source[start:start + length]
        self.source_offset = start + length

    def target_copy(self, start, length):
        self._action(TARGET_COPY, length)
        self._delta(start - self.target_offset)
        for index in range(start, start + length):
            self.target.append(self.target[index])

        self.target_offset = start + length

    def finish(self):
        patch = bytearray(b"BPS1")
        patch += encode_number(len(self.source))
        patch += encode_number(len(self.target))
        patch += encode_number(len(BPS_METADATA))
        patch += BPS_METADATA
        patch += self.actions
        patch += le32(crc32(self.source))
        patch += le32(crc32(self.target))
        patch += le32(crc32(patch))
        return bytes(patch)


# TODO
# The N64 ROM with a new header name, a run of 0xFF, blocks copied from elsewhere in the ROM, and 1 MiB more at the
# end. Every BPS action appears, and both copy actions move backwards and forwards
def make_n64_bps(source):
    writer = BpsWriter(source)

    writer.source_read_to(0x20)
    writer.target_read(b"FIRELIGHT PATCH TEST")

    writer.source_read_to(0x10000)
    writer.target_read(b"\xFF")
    writer.target_copy(0x10000, 0xFFF)

    writer.source_read_to(0x100000)
    writer.source_copy(0x200000, 0x8000)

    writer.source_read_to(0x300000)
    writer.source_copy(0x40000, 0x4000)
    writer.target_copy(0x100000, 0x1000)

    writer.source_read_to(len(source))
    writer.source_copy(0x1000, 0x10000)
    writer.target_copy(0x20, 20)
    writer.target_read(b"\0")
    writer.target_copy(len(writer.target) - 1, N64_TARGET_SIZE - 16 - len(writer.target))
    writer.target_read(b"END OF TEST ROM!")

    assert len(writer.target) == N64_TARGET_SIZE
    for start, length in [(0x10000, 0x1000), (0x100000, 0x8000), (0x300000, 0x5000)]:
        changed = sum(1 for index in range(start, start + length) if source[index] != writer.target[index])
        assert changed > length // 2, "region 0x%X barely changed" % start

    return bytes(writer.target), writer.finish(), writer.action_list


N64_MOD_REGIONS = [
    (0x20, 20),
    (0x10000, 0x1000),
    (0x100000, 0x8000),
    (0x300000, 0x5000),
    (0xB08000, N64_TARGET_SIZE - 0xB08000),
]

#****************
# writers
#****************


def make_ips(source, target):
    assert len(source) == len(target)
    patch = bytearray(b"PATCH")
    records = []

    def run_length(index, end):
        length = 1
        while index + length < end and target[index + length] == target[index] and length < 0xFFFF:
            length += 1

        return length

    for start, end in changed_spans(source, target):
        offset = start
        while offset < end:
            assert offset != IPS_EOF and offset <= 0xFFFFFF
            run = run_length(offset, end)
            if run >= IPS_MIN_RUN:
                patch += offset.to_bytes(3, "big") + b"\0\0" + run.to_bytes(2, "big") + bytes([target[offset]])
                records.append((offset, 1, run))
                offset += run
                continue

            length = 1
            while (offset + length < end and length < IPS_MAX_RECORD_SIZE
                   and run_length(offset + length, end) < IPS_MIN_RUN):
                length += 1

            patch += offset.to_bytes(3, "big") + length.to_bytes(2, "big") + target[offset:offset + length]
            records.append((offset, length, 1))
            offset += length

    patch += b"EOF"
    return bytes(patch), records


def make_ups(source, target):
    patch = bytearray(b"UPS1")
    patch += encode_number(len(source))
    patch += encode_number(len(target))
    size = max(len(source), len(target))
    position = 0
    record_count = 0
    for start, end in changed_spans(source, target):
        assert end < size
        patch += encode_number(start - position)
        for index in range(start, end):
            patch.append(byte_at(source, index) ^ byte_at(target, index))

        patch.append(0)
        position = end + 1
        record_count += 1

    patch += le32(crc32(source))
    patch += le32(crc32(target))
    patch += le32(crc32(patch))
    return bytes(patch), record_count


def make_mod(target, regions):
    inner = bytearray(b"PMSR")
    inner += be32(len(regions))
    for offset, length in regions:
        inner += be32(offset) + be32(length) + target[offset:offset + length]

    return yay0_compress(bytes(inner))


#****************
# Yay0
#****************


def yay0_compress(data):
    flags = []
    links = bytearray()
    chunks = bytearray()
    recent = {}

    def remember(index):
        if index + 3 > len(data):
            return

        positions = recent.setdefault(data[index:index + 3], [])
        positions.append(index)
        if len(positions) > 256:
            del positions[:-64]

    index = 0
    while index < len(data):
        best_length = 0
        best_distance = 0
        longest = min(0x111, len(data) - index)
        for position in reversed(recent.get(data[index:index + 3], [])[-64:]):
            distance = index - position
            if distance > 0x1000:
                break

            length = 0
            while length < longest and data[position + length] == data[index + length]:
                length += 1

            if length > best_length:
                best_length = length
                best_distance = distance
                if length == longest:
                    break

        if best_length >= 3:
            flags.append(0)
            if best_length <= 17:
                links += (((best_length - 2) << 12) | (best_distance - 1)).to_bytes(2, "big")
            else:
                links += (best_distance - 1).to_bytes(2, "big")
                chunks.append(best_length - 18)

            for offset in range(best_length):
                remember(index + offset)

            index += best_length
            continue

        flags.append(1)
        chunks.append(data[index])
        remember(index)
        index += 1

    while len(flags) % 32 != 0:
        flags.append(0)

    masks = bytearray()
    for word in range(0, len(flags), 32):
        value = 0
        for flag in flags[word:word + 32]:
            value = (value << 1) | flag

        masks += be32(value)

    links_offset = 16 + len(masks)
    chunks_offset = links_offset + len(links)
    return b"Yay0" + be32(len(data)) + be32(links_offset) + be32(chunks_offset) + masks + links + chunks


def yay0_decompress(data):
    size = int.from_bytes(data[4:8], "big")
    links = int.from_bytes(data[8:12], "big")
    chunks = int.from_bytes(data[12:16], "big")
    masks = 16
    out = bytearray()
    mask = 0
    flags = 0
    while len(out) < size:
        if mask == 0:
            flags = data[masks]
            masks += 1
            mask = 0x80

        if flags & mask:
            out.append(data[chunks])
            chunks += 1
        else:
            link = int.from_bytes(data[links:links + 2], "big")
            links += 2
            length = link >> 12
            if length == 0:
                length = data[chunks] + 18
                chunks += 1
            else:
                length += 2

            distance = (link & 0xFFF) + 1
            for _ in range(length):
                out.append(out[-distance])

        mask >>= 1

    return bytes(out)


#****************
# readers, for checking what the writers produced
#****************


def apply_ips(patch, source):
    assert patch[:5] == b"PATCH"
    out = bytearray(source)
    index = 5
    while patch[index:index + 3] != b"EOF":
        offset = int.from_bytes(patch[index:index + 3], "big")
        size = int.from_bytes(patch[index + 3:index + 5], "big")
        index += 5
        if size == 0:
            count = int.from_bytes(patch[index:index + 2], "big")
            data = patch[index + 2:index + 3] * count
            index += 3
        else:
            data = patch[index:index + size]
            index += size

        if offset + len(data) > len(out):
            out.extend(bytes(offset + len(data) - len(out)))

        out[offset:offset + len(data)] = data

    return bytes(out)


def apply_ups(patch, source):
    assert patch[:4] == b"UPS1"
    assert crc32(patch[:-4]) == int.from_bytes(patch[-4:], "little")
    assert crc32(source) == int.from_bytes(patch[-12:-8], "little")
    input_size, index = decode_number(patch, 4)
    output_size, index = decode_number(patch, index)
    assert input_size == len(source)
    out = bytearray(source[:output_size]) + bytes(max(0, output_size - len(source)))
    position = 0
    while index < len(patch) - 12:
        skip, index = decode_number(patch, index)
        position += skip
        while patch[index] != 0:
            out[position] = byte_at(source, position) ^ patch[index]
            position += 1
            index += 1

        index += 1
        position += 1

    assert crc32(out) == int.from_bytes(patch[-8:-4], "little")
    return bytes(out)


def apply_bps(patch, source):
    assert patch[:4] == b"BPS1"
    assert crc32(patch[:-4]) == int.from_bytes(patch[-4:], "little")
    assert crc32(source) == int.from_bytes(patch[-12:-8], "little")
    input_size, index = decode_number(patch, 4)
    output_size, index = decode_number(patch, index)
    metadata_size, index = decode_number(patch, index)
    index += metadata_size
    assert input_size == len(source)
    out = bytearray()
    source_offset = 0
    target_offset = 0
    while index < len(patch) - 12:
        value, index = decode_number(patch, index)
        kind = value & 3
        length = (value >> 2) + 1
        if kind == SOURCE_READ:
            out += source[len(out):len(out) + length]
        elif kind == TARGET_READ:
            out += patch[index:index + length]
            index += length
        else:
            delta, index = decode_number(patch, index)
            delta = -(delta >> 1) if delta & 1 else delta >> 1
            if kind == SOURCE_COPY:
                source_offset += delta
                out += source[source_offset:source_offset + length]
                source_offset += length
            else:
                target_offset += delta
                for _ in range(length):
                    out.append(out[target_offset])
                    target_offset += 1

    assert len(out) == output_size
    assert crc32(out) == int.from_bytes(patch[-8:-4], "little")
    return bytes(out)


def apply_mod(patch, source):
    inner = yay0_decompress(patch)
    assert inner[:4] == b"PMSR"
    count = int.from_bytes(inner[4:8], "big")
    out = bytearray(source)
    index = 8
    for _ in range(count):
        offset = int.from_bytes(inner[index:index + 4], "big")
        length = int.from_bytes(inner[index + 4:index + 8], "big")
        index += 8
        if offset + length > len(out):
            out.extend(bytes(offset + length - len(out)))

        out[offset:offset + length] = inner[index:index + length]
        index += length

    return bytes(out), count


#****************
# main
#****************


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("directory", nargs="?",
                        default=pathlib.Path(__file__).resolve().parent.parent / "test_resources", type=pathlib.Path)
    directory = parser.parse_args().directory

    gba = (directory / GBA_ROM).read_bytes()
    n64 = (directory / N64_ROM).read_bytes()

    gba_target = make_gba_target(gba)
    n64_target, bps, bps_actions = make_n64_bps(n64)

    ips, ips_records = make_ips(gba, gba_target)
    ups, ups_record_count = make_ups(gba, gba_target)
    mod = make_mod(n64_target, N64_MOD_REGIONS)

    assert apply_ips(ips, gba) == gba_target
    assert apply_ups(ups, gba) == gba_target
    assert apply_bps(bps, n64) == n64_target
    mod_output, mod_record_count = apply_mod(mod, n64)
    assert mod_output == n64_target

    stem_gba = pathlib.Path(GBA_ROM).stem
    stem_n64 = pathlib.Path(N64_ROM).stem
    outputs = {
        stem_gba + ".ips": ips,
        stem_gba + ".ups": ups,
        stem_n64 + ".bps": bps,
        stem_n64 + ".mod": mod,
    }
    for name, data in outputs.items():
        (directory / name).write_bytes(data)
        print("wrote %s (%d bytes)" % (name, len(data)))

    print()
    print("GBA: size %d, crc 0x%08X -> patched size %d, crc 0x%08X" % (
        len(gba), crc32(gba), len(gba_target), crc32(gba_target)))
    print("N64: size %d, crc 0x%08X -> patched size %d, crc 0x%08X" % (
        len(n64), crc32(n64), len(n64_target), crc32(n64_target)))
    print()
    print("IPS: %d records (offset, size, repeat):" % len(ips_records))
    for record in ips_records:
        print("  {%d, %d, %d}," % record)

    print("UPS: %d records, patch crc 0x%08X" % (ups_record_count, crc32(ups[:-4])))
    print("BPS: %d actions, metadata %r, patch crc 0x%08X (type, length, relative offset):" % (
        len(bps_actions), BPS_METADATA.decode(), crc32(bps[:-4])))
    for action in bps_actions:
        print("  {%d, %d, %d}," % action)

    print("MOD: %d records, decompressed %d bytes" % (mod_record_count, len(yay0_decompress(mod))))


if __name__ == "__main__":
    main()
