"""Read-only Windows CPU and available-memory snapshots during timing audits."""
import ctypes
import json
import os
import time

class FileTime(ctypes.Structure):
    _fields_=[('low',ctypes.c_uint32),('high',ctypes.c_uint32)]
    def value(self): return (self.high<<32)|self.low

def snapshot():
    idle,kernel,user=FileTime(),FileTime(),FileTime()
    if not ctypes.windll.kernel32.GetSystemTimes(ctypes.byref(idle),ctypes.byref(kernel),ctypes.byref(user)):
        raise ctypes.WinError()
    return idle.value(),kernel.value()+user.value()

if __name__=='__main__':
    previous=snapshot()
    for i in range(5):
        time.sleep(1)
        current=snapshot()
        idle=current[0]-previous[0]; total=current[1]-previous[1]
        print(json.dumps(dict(time=time.strftime('%Y-%m-%d %H:%M:%S'),
                             cpu_busy_percent=round(100*(1-idle/total),2),
                             logical_processors=os.cpu_count())),flush=True)
        previous=current
