# Compares the loader with Windows' own XInput: same numbers, same names, same answers.
import ctypes, os, pathlib, sys
import pefile

ours = pathlib.Path(sys.argv[1]).resolve()
windows = pathlib.Path(os.environ['SystemRoot'], 'System32', 'xinput1_4.dll')

def exports(path):
    image = pefile.PE(str(path), fast_load=True)
    image.parse_data_directories([0])
    return {e.ordinal: e.name for e in image.DIRECTORY_ENTRY_EXPORT.symbols if e.address}

a, b = exports(ours), exports(windows)
b.pop(1, None)  # Windows lists its own DllMain, which nothing calls
assert a == b, f'exports differ: {sorted(set(a.items()) ^ set(b.items()), key=str)}'
one, two = ctypes.WinDLL(str(ours)), ctypes.WinDLL(str(windows))
for number, size in ((2, 16), (100, 20)):
    for pad in range(5):
        x, y = ctypes.create_string_buffer(size), ctypes.create_string_buffer(size)
        assert one[number](pad, x) == two[number](pad, y), f'function {number} pad {pad} differs'
x, y = ctypes.create_string_buffer(20), ctypes.create_string_buffer(20)
assert one[4](0, 0, x) == two[4](0, 0, y) and x.raw == y.raw, 'capabilities differ'
print('Loader matches Windows XInput:', len(a), 'exports')
