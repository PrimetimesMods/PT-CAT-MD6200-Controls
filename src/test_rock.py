"""Validate the supported local file as data, then run the mocked site tests."""
from pathlib import Path
from ctypes import CDLL, c_size_t, c_void_p, c_ubyte
import sys, struct

exe, dll = map(Path,sys.argv[1:3])
raw = exe.read_bytes()
pe = struct.unpack_from('<I',raw,60)[0]
assert raw[pe:pe+6] == b'PE\0\0\x64\x86' and b'8bc760ee0dcf' in raw
count = struct.unpack_from('<H',raw,pe+6)[0]
section = pe+24+struct.unpack_from('<H',raw,pe+20)[0]
image = bytearray(struct.unpack_from('<I',raw,pe+24+56)[0])
for i in range(count):
    address, size, start = struct.unpack_from('<III',raw,section+40*i+12)
    if size:
        image[address:address+size] = raw[start:start+size]

# These read-only checks anchor the config field and the remote's acceptance
# criteria to the installed binary. The plugin does not call the remote.
def matches(at, hex_bytes):
    data=bytes.fromhex(hex_bytes)
    assert image[at:at+len(data)]==data, f'Unexpected game logic at {at:x}'

def destination(after):
    return after+struct.unpack_from('<i',image,after-4)[0]

# rock.toml [belt] max_charges is read with the integer parser and stored
# directly into the config record. Native placement compares the player's
# existing count with this field, then sets charged, owner and fire_tick=-1.
key=destination(0x6f3803)
assert image[key:key+12]==b'max_charges\0'
matches(0x6f380b,'e8 e0 bb 2f 01 c5 fa 10 57 20 48 8d 15 da ff 6b 01 48 89 e9 89 47 1c')
matches(0xd31030,'44 8b 8e f8 16 01 00')
matches(0xd318c2,'45 39 c1 0f 8e d1 03 00 00')
matches(0xd31749,'8b 53 14 c6 41 34 01 89 51 48')
matches(0xd31928,'c7 81 84 00 00 00 ff ff ff ff')
# The vanilla remote walks all 0xa0-byte bores and collects pointers to
# charged, player-owned, unscheduled entries. Its list grows as necessary
# and the final loop visits the collected count.
assert destination(0xda1d52)==0xd38380
matches(0xd3839a,'48 8b 86 f0 09 00 00 4c 8b 8e e8 09 00 00 4c 8d 14 80 49 c1 e2 05 4d 01 ca')
matches(0xd383ec,'41 80 79 34 00 74 ed 8b 86 14 5c 01 00 41 39 41 48 75 e1 41 8b 81 84 00 00 00 85 c0 79 d6')
assert destination(0xd38417)==0xd38747
matches(0xd38747,'48 8d 2c 3f 4c 39 e5 49 0f 42 ec')
matches(0xd385d5,'49 83 c0 01 03 86 bc 74 01 00 89 82 84 00 00 00 49 39 f8 75 d6')
print('Verified integer charge limit, per-player count check and variable-length remote list.')
test = CDLL(str(dll.resolve())).rock_test
test.argtypes = [c_void_p,c_size_t]
result = test((c_ubyte*len(image)).from_buffer(image),len(image))
assert result>0,f'rock_test failed at test_rock.c line {-result}'
print(f'Checked ten native calls on 8bc760ee0dcf and passed {result} assertions with mock site callbacks.')
