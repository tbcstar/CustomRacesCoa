
import ctypes, sys
from ctypes import wintypes

dbghelp = ctypes.WinDLL('dbghelp', use_last_error=True)
dbghelp.SymSetOptions(0x00000010 | 0x00000002)  # UNDNAME | LOAD_LINES?
kernel32 = ctypes.WinDLL('kernel32'); kernel32.GetCurrentProcess.restype = ctypes.c_void_p; h = ctypes.c_void_p(kernel32.GetCurrentProcess())
dbghelp.SymInitialize.argtypes=[ctypes.c_void_p, ctypes.c_char_p, wintypes.BOOL]
dbghelp.SymInitialize.restype=wintypes.BOOL
if not dbghelp.SymInitialize(h, None, True):
    print("SymInitialize fail", ctypes.get_last_error()); sys.exit(1)

class SYMBOL_INFO(ctypes.Structure):
    _fields_ = [('SizeOfStruct', wintypes.ULONG), ('TypeIndex', wintypes.ULONG), ('Reserved', ctypes.c_ulonglong*2),
                ('Index', wintypes.ULONG), ('Size', wintypes.ULONG), ('ModBase', ctypes.c_ulonglong),
                ('Flags', wintypes.ULONG), ('Value', ctypes.c_ulonglong), ('Address', ctypes.c_ulonglong),
                ('Register', wintypes.ULONG), ('Scope', wintypes.ULONG), ('Tag', wintypes.ULONG),
                ('NameLen', wintypes.ULONG), ('MaxNameLen', wintypes.ULONG), ('Name', ctypes.c_char*4096)]
# Correct layout: Name is right after MaxNameLen; ULONG fields alignment...
dbghelp.SymLoadModuleExW.argtypes=[ctypes.c_void_p, ctypes.c_void_p, ctypes.c_wchar_p, ctypes.c_wchar_p, ctypes.c_ulonglong, wintypes.DWORD, ctypes.c_void_p, wintypes.DWORD]
dbghelp.SymLoadModuleExW.restype=ctypes.c_ulonglong
base = dbghelp.SymLoadModuleExW(h, None, r'bin\Win\CoA64.exe', r'bin\Win\CoA64.pdb', 0x140000000, 0, None, 0)
print('module base', hex(base), 'err', ctypes.get_last_error())

dbghelp.SymFromAddr.argtypes=[ctypes.c_void_p, ctypes.c_ulonglong, ctypes.POINTER(ctypes.c_ulonglong), ctypes.c_void_p]
dbghelp.SymFromAddr.restype=wintypes.BOOL

def lookup(addr):
    si = SYMBOL_INFO()
    si.SizeOfStruct = ctypes.sizeof(SYMBOL_INFO)
    si.MaxNameLen = 4000
    disp = ctypes.c_ulonglong()
    if dbghelp.SymFromAddr(h, addr, ctypes.byref(disp), ctypes.byref(si)):
        return si.Name.decode('utf-8','replace'), disp.value, si.Size, si.ModBase
    return None, 0, 0, 0

for a in [0x140038ec3, 0x14123a388, 0x14123a380, 0x14123a390, 0x14123a398]:
    print(hex(a), lookup(a))
