"""Exercise the actual recorder through USB loss and a changed COM port."""
import runpy,sys,types
from pathlib import Path
from unittest.mock import patch

opened=[]
enumerations=0
class SerialException(OSError):pass
def device(port,serial_number):
    return types.SimpleNamespace(device=port,serial_number=serial_number,vid=0x303a,pid=0x4011)
def comports():
    global enumerations
    enumerations+=1
    return [device('COM17','LAB')] if enumerations<=2 else [device('COM99','OTHER'),device('COM18','LAB')]
class Stream:
    def __init__(self,port,*args,**kwargs):
        opened.append(port);self.n=len(opened);self.reads=0
    def __enter__(self):return self
    def __exit__(self,*args):self.close()
    def close(self):pass
    def readline(self):
        self.reads+=1
        if self.n==1:raise SerialException('simulated USB reset')
        if self.reads==1:return b'ms=123 cpu_mhz=80 temp_c=nan temp_err=0x106 wifi_rx=7\n'
        raise KeyboardInterrupt()
serial=types.ModuleType('serial');serial.Serial=Stream;serial.SerialException=SerialException
tools=types.ModuleType('serial.tools');ports=types.ModuleType('serial.tools.list_ports');ports.comports=comports
tools.list_ports=ports;serial.tools=tools
modules={'serial':serial,'serial.tools':tools,'serial.tools.list_ports':ports}
label='recorder-reconnect-selftest'
with patch.dict(sys.modules,modules),patch.object(sys,'argv',['record-diagnostics.py','--port','COM17','--label',label]):
    try:runpy.run_path(str(Path(__file__).resolve().parents[1]/'tools/record-diagnostics.py'),run_name='__main__')
    except KeyboardInterrupt:pass
log=(Path(__file__).resolve().parents[1]/'evidence'/('firmware-diagnostics-'+label+'.log')).read_text()
assert opened==['COM17','COM18'],opened
assert 'DISCONNECTED ' in log and 'RECONNECTED ' in log and 'COM18 LAB' in log
assert 'wifi_rx=7' in log
print('PASS: recorder resumes on the same USB serial after reset/port change and ignores another board')
