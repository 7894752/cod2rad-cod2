"""Run the Visual Studio 2005 Beta 2 AMD64 linker with a fixed heap layout. Never runs the linked program.

link.exe 8.00.50215.44 has two behaviours that depend on where Windows places its memory:

1. Identical-code folding (/OPT:ICF) builds its comparison keys partly from the addresses of the
   linker's own internal heap pools, so the keys change from one run to the next.
2. Functions and unwind records whose keys are completely equal are sorted with qsort, which leaves
   their order among themselves arbitrary.

Both decide which of several identical functions survives and where code and unwind data land, so two
links of the same objects can differ. This module makes the result repeatable without changing the
linker's work otherwise: it writes a private copy of x86_amd64/link.exe with one added section that

- reserves the linker's seven heap pools at fixed addresses (the call at 0x479074 that creates a pool
  is redirected to a routine that asks VirtualAlloc for the recorded address first), and
- after the folding sort (the qsort return at 0x4533d8) exchanges the recorded entries of runs whose
  keys are fully equal, on the first sort (code) and the fourth sort (unwind data) only. Each exchange
  is applied only if the slot holds the recorded entry, and every exchange stays inside a run of equal
  keys, so the linker's own ordering rules are never overridden.

The copy is started suspended, the pool ranges are reserved in the new process before its first
instruction runs so that Windows cannot place anything else there, and then it is resumed. The
original link.exe is only read.
"""
from __future__ import annotations
import ctypes
import struct
from pathlib import Path

SITE_POOL, SITE_POOL_ORIG = 0x479074, bytes.fromhex('556a00ffd3')
SITE_SORT, SITE_SORT_ORIG = 0x4533d8, bytes.fromhex('8b2d50aa4a00')
VIRTUAL_ALLOC, VIRTUAL_FREE = 0x4010fc, 0x4010f8
QSORT_IMPORT = 0x4aaa50
POOL_SIZE = 0x400000


def patched_linker(original: bytes, pools: list[int], text_swaps: list[dict], xdata_swaps: list[dict]) -> bytes:
    """Return link.exe with the added `.icfpat` section described in the module documentation."""
    d = bytearray(original)
    pe = struct.unpack_from('<I', d, 0x3c)[0]
    nsec = struct.unpack_from('<H', d, pe + 6)[0]
    opt = pe + 24
    optsz = struct.unpack_from('<H', d, pe + 20)[0]
    base = struct.unpack_from('<I', d, opt + 28)[0]
    salign, falign = struct.unpack_from('<II', d, opt + 32)
    sh = opt + optsz
    last = sh + 40 * (nsec - 1)
    lvs, lva = struct.unpack_from('<II', d, last + 8)
    va = (lva + lvs + salign - 1) // salign * salign

    secdir = opt + 96 + 4 * 8
    cert_off, cert_sz = struct.unpack_from('<II', d, secdir)
    if cert_off:
        del d[cert_off:cert_off + cert_sz]
        struct.pack_into('<II', d, secdir, 0, 0)
    raw = (len(d) + falign - 1) // falign * falign
    if sh + 40 * (nsec + 1) > struct.unpack_from('<I', d, opt + 60)[0]:
        raise ValueError('No room for another section header')

    def file_off(v: int) -> int:
        r = v - base
        for i in range(nsec):
            o = sh + 40 * i
            vs_, va_, rs_, ro_ = struct.unpack_from('<IIII', d, o + 8)
            if va_ <= r < va_ + max(vs_, rs_):
                return ro_ + r - va_
        raise ValueError(hex(v))

    def u32(v: int) -> bytes:
        return struct.pack('<I', v & 0xffffffff)

    tbl0 = [(int(e['slot']), int(e['old']), int(e['new'])) for e in text_swaps]
    tbl3 = [(int(e['slot']), int(e['old']), int(e['new'])) for e in xdata_swaps]
    S = base + va
    CNT, SCNT, POOLT, RES = S + 0x00, S + 0x04, S + 0x10, S + 0x2c
    TBL0 = S + 0x60
    TBL3 = (TBL0 + 12 * (len(tbl0) + 1) + 15) & ~15
    C1 = (TBL3 + 12 * (len(tbl3) + 1) + 15) & ~15

    # Pool creation: release the placeholder reserved at start-up, then ask for the recorded address
    # (falls back to any address if that fails, which only makes the result unrepeatable).
    release = b''.join([b'\x52', b'\x68' + u32(0x8000), b'\x6a\x00', b'\x52', b'\xff\x15' + u32(VIRTUAL_FREE), b'\x5a'])
    c1 = b''.join([
        b'\xa1' + u32(CNT), b'\xff\x05' + u32(CNT), b'\x31\xd2', b'\x83\xf8\x07', b'\x73' + bytes([7 + len(release)]),
        b'\x8b\x14\x85' + u32(POOLT), release,
        b'\x6a\x04', b'\x68' + u32(0x2000), b'\x55', b'\x52', b'\xff\xd3',
        b'\x85\xc0', b'\x75\x0c',
        b'\x6a\x04', b'\x68' + u32(0x2000), b'\x55', b'\x6a\x00', b'\xff\xd3',
        b'\xc2\x08\x00',
    ])
    C2 = (C1 + len(c1) + 15) & ~15

    # After the folding qsort: apply the recorded exchanges on sort call 0 (code) and 3 (unwind data).
    inner = b''.join([
        b'\x8b\x56\x04',            # mov edx, [esi+4]      recorded entry
        b'\x39\x14\x8f',            # cmp [edi+ecx*4], edx
        b'\x75\x06',                # jne next              slot holds something else: leave it
        b'\x8b\x56\x08',            # mov edx, [esi+8]
        b'\x89\x14\x8f',            # mov [edi+ecx*4], edx
        b'\x83\xc6\x0c',            # add esi, 12
    ])
    loop_hdr = b'\x8b\x0e\x83\xf9\xff'
    je_done = b'\x74' + bytes([len(inner) + 2])
    jmp_back = b'\xeb' + struct.pack('<b', -(len(loop_hdr) + len(je_done) + len(inner) + 2))
    apply_blk = b'\x8b\x7c\x24\x24' + loop_hdr + je_done + inner + jmp_back
    tail = b'\x61' + b'\x8b\x2d' + u32(QSORT_IMPORT) + b'\xc3'
    set3 = b'\xbe' + u32(TBL3)
    jne_tail = b'\x75' + bytes([len(set3) + len(apply_blk)])
    chk3 = b'\x83\xf8\x03' + jne_tail + set3
    set0_jmp = b'\xbe' + u32(TBL0) + b'\xeb' + bytes([len(chk3)])
    jne_chk3 = b'\x75' + bytes([len(set0_jmp)])
    head = b'\x60' + b'\xa1' + u32(SCNT) + b'\xff\x05' + u32(SCNT) + b'\x85\xc0' + jne_chk3 + set0_jmp + chk3
    c2 = head + apply_blk + tail

    # Entry: reserve the seven pool ranges, then continue at the original entry point.
    C0 = (C2 + len(c2) + 15) & ~15
    entry_rva = struct.unpack_from('<I', d, opt + 16)[0]
    l0 = b''.join([
        b'\x8b\x04\xb5' + u32(POOLT), b'\x6a\x04', b'\x68' + u32(0x2000), b'\x68' + u32(POOL_SIZE), b'\x50',
        b'\xff\x15' + u32(VIRTUAL_ALLOC), b'\x89\x04\xb5' + u32(RES), b'\x46', b'\x83\xfe\x07',
    ])
    c0 = b'\x56\x31\xf6' + l0 + b'\x72' + struct.pack('<b', -(len(l0) + 2)) + b'\x5e'
    jmp_at = C0 + len(c0)
    c0 += b'\xe9' + struct.pack('<i', (base + entry_rva) - (jmp_at + 5))

    size = C0 - S + len(c0)
    sec = bytearray(size)
    sec[C0 - S:C0 - S + len(c0)] = c0
    struct.pack_into('<I', d, opt + 16, C0 - base)
    struct.pack_into('<7I', sec, POOLT - S, *pools)
    for k, entry in enumerate(tbl0):
        struct.pack_into('<III', sec, TBL0 - S + 12 * k, *entry)
    struct.pack_into('<III', sec, TBL0 - S + 12 * len(tbl0), 0xffffffff, 0, 0)
    for k, entry in enumerate(tbl3):
        struct.pack_into('<III', sec, TBL3 - S + 12 * k, *entry)
    struct.pack_into('<III', sec, TBL3 - S + 12 * len(tbl3), 0xffffffff, 0, 0)
    sec[C1 - S:C1 - S + len(c1)] = c1
    sec[C2 - S:C2 - S + len(c2)] = c2

    rsz = (size + falign - 1) // falign * falign
    d += b'\0' * (raw - len(d))
    d += bytes(sec) + b'\0' * (rsz - size)
    hdr = sh + 40 * nsec
    d[hdr:hdr + 40] = b'.icfpat\0' + struct.pack('<IIIIIIHHI', size, va, rsz, raw, 0, 0, 0, 0, 0xE0000060)
    struct.pack_into('<H', d, pe + 6, nsec + 1)
    struct.pack_into('<I', d, opt + 56, (va + size + salign - 1) // salign * salign)

    o = file_off(SITE_POOL)
    if bytes(d[o:o + 5]) != SITE_POOL_ORIG:
        raise ValueError('Unexpected linker bytes at the pool site')
    d[o:o + 5] = b'\xe8' + struct.pack('<i', C1 - (SITE_POOL + 5))
    o = file_off(SITE_SORT)
    if bytes(d[o:o + 6]) != SITE_SORT_ORIG:
        raise ValueError('Unexpected linker bytes at the sort site')
    d[o:o + 6] = b'\xe8' + struct.pack('<i', C2 - (SITE_SORT + 5)) + b'\x90'
    struct.pack_into('<I', d, opt + 64, 0)
    return bytes(d)


def run_pinned(link_exe: Path, cwd: Path, response: Path, pools: list[int], env: dict, log: Path) -> int:
    """Start the patched linker suspended, reserve the pool ranges, resume it and wait for it."""
    from ctypes import wintypes as W
    k32 = ctypes.WinDLL('kernel32', use_last_error=True)

    class STARTUPINFO(ctypes.Structure):
        _fields_ = [
            ('cb', W.DWORD), ('lpReserved', W.LPWSTR), ('lpDesktop', W.LPWSTR), ('lpTitle', W.LPWSTR),
            ('dwX', W.DWORD), ('dwY', W.DWORD), ('dwXSize', W.DWORD), ('dwYSize', W.DWORD),
            ('dwXCountChars', W.DWORD), ('dwYCountChars', W.DWORD), ('dwFillAttribute', W.DWORD),
            ('dwFlags', W.DWORD), ('wShowWindow', W.WORD), ('cbReserved2', W.WORD),
            ('lpReserved2', ctypes.c_void_p), ('hStdInput', W.HANDLE), ('hStdOutput', W.HANDLE),
            ('hStdError', W.HANDLE),
        ]

    class PROCESS_INFORMATION(ctypes.Structure):
        _fields_ = [('hProcess', W.HANDLE), ('hThread', W.HANDLE), ('dwProcessId', W.DWORD), ('dwThreadId', W.DWORD)]

    class SECURITY_ATTRIBUTES(ctypes.Structure):
        _fields_ = [('nLength', W.DWORD), ('lpSecurityDescriptor', ctypes.c_void_p), ('bInheritHandle', W.BOOL)]

    k32.VirtualAllocEx.restype = ctypes.c_void_p
    k32.VirtualAllocEx.argtypes = [W.HANDLE, ctypes.c_void_p, ctypes.c_size_t, W.DWORD, W.DWORD]
    k32.CreateFileW.restype = W.HANDLE
    k32.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, ctypes.c_void_p, W.DWORD, W.DWORD, W.HANDLE]

    sa = SECURITY_ATTRIBUTES(ctypes.sizeof(SECURITY_ATTRIBUTES), None, True)
    output = k32.CreateFileW(str(log), 0x40000000, 1, ctypes.byref(sa), 2, 0x80, None)
    if output in (None, W.HANDLE(-1).value):
        raise OSError(ctypes.get_last_error(), 'Cannot create the linker log')
    command = '"%s" "@%s"' % (link_exe, response)
    block = ctypes.create_unicode_buffer(''.join('%s=%s\0' % item for item in env.items()) + '\0')
    si, pi = STARTUPINFO(), PROCESS_INFORMATION()
    si.cb = ctypes.sizeof(STARTUPINFO)
    si.dwFlags = 0x100
    si.hStdOutput = si.hStdError = output
    CREATE_SUSPENDED, CREATE_UNICODE_ENVIRONMENT, CREATE_NO_WINDOW, BELOW_NORMAL = 0x4, 0x400, 0x08000000, 0x4000
    flags = CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT | CREATE_NO_WINDOW | BELOW_NORMAL
    try:
        if not k32.CreateProcessW(str(link_exe), ctypes.create_unicode_buffer(command), None, None, True, flags,
                                  block, str(cwd), ctypes.byref(si), ctypes.byref(pi)):
            raise OSError(ctypes.get_last_error(), 'CreateProcessW failed')
    finally:
        k32.CloseHandle(output)
    try:
        for address in pools:
            got = k32.VirtualAllocEx(pi.hProcess, address, POOL_SIZE, 0x2000, 0x01)
            if got != address:
                raise OSError(ctypes.get_last_error(), 'Cannot reserve linker pool at %#x' % address)
        k32.ResumeThread(pi.hThread)
        k32.WaitForSingleObject(pi.hProcess, 0xFFFFFFFF)
        code = W.DWORD()
        k32.GetExitCodeProcess(pi.hProcess, ctypes.byref(code))
        return int(code.value)
    except BaseException:
        k32.TerminateProcess(pi.hProcess, 1)
        raise
    finally:
        k32.CloseHandle(pi.hThread)
        k32.CloseHandle(pi.hProcess)
