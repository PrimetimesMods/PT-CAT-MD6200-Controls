"""Check the real build signatures before exercising the connected control callbacks."""
from ctypes import CDLL, c_size_t, c_void_p, c_ubyte
from test_rock import image, dll

run = CDLL(str(dll.resolve())).controls_test
run.argtypes = [c_void_p,c_size_t]
result = run((c_ubyte*len(image)).from_buffer(image),len(image))
assert result>0,f'controls_test failed at test_controls.c line {-result}'
print(f'ML_TICK, Lua sampling, cab readout, mast/feed interlocks and 30-hole sequence passed {result} assertions.')
