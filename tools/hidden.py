"""Starts a program of Windows on a desktop of its own, where its windows are not seen and never take the focus."""
import ctypes
from ctypes import wintypes

kernel32, user32 = (ctypes.WinDLL(n, use_last_error=True) for n in ('kernel32', 'user32'))
WAIT_TIMEOUT, GENERIC_ALL = 0x102, 0x10000000


class Startup(ctypes.Structure):
    _fields_ = [('cb', wintypes.DWORD), ('reserved', wintypes.LPWSTR), ('desktop', wintypes.LPWSTR), ('title', wintypes.LPWSTR)] + \
        [(n, wintypes.DWORD) for n in ('x', 'y', 'width', 'height', 'columns', 'rows', 'fill', 'flags')] + \
        [('show', wintypes.WORD), ('reserved_bytes', wintypes.WORD), ('reserved2', ctypes.c_void_p)] + \
        [(n, wintypes.HANDLE) for n in ('stdin', 'stdout', 'stderr')]


class Started(ctypes.Structure):
    _fields_ = [('process', wintypes.HANDLE), ('thread', wintypes.HANDLE), ('pid', wintypes.DWORD), ('tid', wintypes.DWORD)]


user32.CreateDesktopW.restype = wintypes.HANDLE
user32.CreateDesktopW.argtypes = [wintypes.LPCWSTR, ctypes.c_void_p, ctypes.c_void_p, wintypes.DWORD, wintypes.DWORD, ctypes.c_void_p]
user32.CloseDesktop.argtypes = [wintypes.HANDLE]
kernel32.CreateProcessW.argtypes = [wintypes.LPCWSTR, wintypes.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, wintypes.BOOL, wintypes.DWORD,
                                    ctypes.c_void_p, wintypes.LPCWSTR, ctypes.POINTER(Startup), ctypes.POINTER(Started)]
for name in ('WaitForSingleObject', 'TerminateProcess'):
    getattr(kernel32, name).argtypes = [wintypes.HANDLE, wintypes.DWORD]
kernel32.CloseHandle.argtypes = [wintypes.HANDLE]


class Hidden:
    """As much of subprocess.Popen as tools/build.py uses."""

    def __init__(self, command, cwd):
        import subprocess
        self.desktop = user32.CreateDesktopW('ff4tay-tests', None, None, 0, GENERIC_ALL, None)
        if not self.desktop:
            raise ctypes.WinError(ctypes.get_last_error())
        startup, started = Startup(desktop='ff4tay-tests'), Started()
        startup.cb = ctypes.sizeof(startup)
        line = ctypes.create_unicode_buffer(subprocess.list2cmdline(command))
        if not kernel32.CreateProcessW(None, line, None, None, False, 0, None, cwd, ctypes.byref(startup), ctypes.byref(started)):
            error = ctypes.get_last_error()
            user32.CloseDesktop(self.desktop)
            raise ctypes.WinError(error)
        kernel32.CloseHandle(started.thread)
        self.handle, self.pid, self.over = started.process, started.pid, False

    def poll(self):
        if not self.over and kernel32.WaitForSingleObject(self.handle, 0) != WAIT_TIMEOUT:
            self.wait()
        return 0 if self.over else None

    def kill(self):
        if not self.over:
            kernel32.TerminateProcess(self.handle, 1)

    def wait(self):
        if not self.over:
            kernel32.WaitForSingleObject(self.handle, 0xFFFFFFFF)
            kernel32.CloseHandle(self.handle)
            user32.CloseDesktop(self.desktop)
            self.over = True
