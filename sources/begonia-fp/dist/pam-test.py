#!/usr/bin/python3
# pam-test.py SERVICE USER: run pam_authenticate + pam_acct_mgmt, print the prompts
import ctypes, sys
from ctypes import c_int, c_char_p, c_void_p, POINTER, Structure, CFUNCTYPE, cast, sizeof
pam = ctypes.CDLL("libpam.so.0"); libc = ctypes.CDLL(None)
class Msg(Structure): _fields_ = [("style", c_int), ("msg", c_char_p)]
class Resp(Structure): _fields_ = [("resp", c_void_p), ("code", c_int)]
CONV = CFUNCTYPE(c_int, c_int, POINTER(POINTER(Msg)), POINTER(POINTER(Resp)), c_void_p)
class Conv(Structure): _fields_ = [("conv", CONV), ("data", c_void_p)]
libc.calloc.restype = c_void_p
def conv(n, msgs, resp, data):
    r = libc.calloc(n, sizeof(Resp))
    for i in range(n):
        print("PAM msg", msgs[i].contents.style, msgs[i].contents.msg.decode(), flush=True)
    resp[0] = cast(r, POINTER(Resp)); return 0
cb = CONV(conv); c = Conv(cb, None); h = c_void_p()
pam.pam_strerror.restype = c_char_p
r = pam.pam_start(sys.argv[1].encode(), sys.argv[2].encode(), ctypes.byref(c), ctypes.byref(h))
print("start", r)
r = pam.pam_authenticate(h, 0); print("authenticate", r, pam.pam_strerror(h, r).decode())
if r == 0:
    r = pam.pam_acct_mgmt(h, 0); print("acct_mgmt", r, pam.pam_strerror(h, r).decode())
pam.pam_end(h, r)
