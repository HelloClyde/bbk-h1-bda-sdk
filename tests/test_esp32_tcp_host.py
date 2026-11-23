"""Production ESP TCP worker with POSIX task/socket boundaries, local test peer."""
import ctypes as c,hashlib,json,socket,subprocess,threading,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/esp32-tcp';TEST=ROOT/'tests/esp32/tcp_host';COMMON=ROOT/'sdk/esp32/common';ESP=ROOT/'sdk/esp32/esp32/main'
class Info(c.Structure):_fields_=[(n,c.c_uint32) for n in ('id','state','error','received','delivered','rx_buffered','accepted','sent','tx_buffered')]
def main():
    OUT.mkdir(parents=True,exist_ok=True);sources=[ESP/'h1net_tcp_backend.c',TEST/'host_port.c']+[COMMON/n for n in ('h1net_tcp.c','h1net_wire.c','h1net_client.c','h1net_server.c')]
    subprocess.run(['gcc','-O2','-Wall','-Wextra','-Werror','-Wno-misleading-indentation','-D_POSIX_C_SOURCE=200809L','-pthread','-shared','-fPIC','-I'+str(TEST),'-I'+str(COMMON),'-I'+str(ESP),*map(str,sources),'-o',str(OUT/'esp_tcp_host.so')],check=True)
    lib=c.CDLL(str(OUT/'esp_tcp_host.so'));lib.host_init.restype=c.c_void_p;client=lib.host_init();lib.h1net_tcp_open.argtypes=[c.c_void_p,c.c_char_p,c.c_uint,c.c_uint32,c.POINTER(c.c_uint32)];lib.h1net_tcp_get_info.argtypes=[c.c_void_p,c.c_uint32,c.POINTER(Info)];lib.h1net_tcp_write.argtypes=[c.c_void_p,c.c_uint32,c.c_uint32,c.c_void_p,c.c_uint];lib.h1net_tcp_read.argtypes=[c.c_void_p,c.c_uint32,c.c_uint32,c.c_void_p,c.c_uint,c.POINTER(c.c_uint)];lib.h1net_tcp_close.argtypes=[c.c_void_p,c.c_uint32]
    checks=0
    def check(ok):
        nonlocal checks
        assert ok,'TCP check '+str(checks+1);checks+=1
    listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(.2);stop=threading.Event();peers=[];workers=[];length=24000
    def serve(sock):
        received=0
        try:
            with sock:
                sock.settimeout(3)
                while not stop.is_set():
                    data=sock.recv(317)
                    if not data:break
                    received+=len(data)
                    for at in range(0,len(data),37):sock.sendall(data[at:at+37])
                    if received==length:break
        except (OSError,TimeoutError):pass
    def accept():
        while not stop.is_set():
            try:s,_=listener.accept()
            except socket.timeout:continue
            except OSError:break
            peers.append(s);t=threading.Thread(target=serve,args=(s,),daemon=True);workers.append(t);t.start()
    thread=threading.Thread(target=accept,daemon=True);thread.start();port=listener.getsockname()[1]
    def opened():
        id=c.c_uint32();check(lib.h1net_tcp_open(client,b'127.0.0.1',port,1000,c.byref(id))==0);return id.value
    def info(id):
        value=Info();check(lib.h1net_tcp_get_info(client,id,c.byref(value))==0);return value
    def connected(id):
        end=time.monotonic()+3
        while time.monotonic()<end:
            value=info(id)
            if value.state!=1:check(value.state==2);return
            time.sleep(.005)
        raise TimeoutError('connect')
    try:
        id=opened();connected(id);pattern=bytes((i*73+19)&255 for i in range(length));sent=0
        while sent<len(pattern):
            part=pattern[sent:sent+504];e=lib.h1net_tcp_write(client,id,sent,part,len(part))
            if e:check(e==-4 and lib.host_remote_status()==2);time.sleep(.005)
            else:sent+=len(part)
        check(lib.h1net_tcp_write(client,id,0,b'x',1)==-4 and lib.host_remote_status()==1)
        actual=bytearray();buffer=c.create_string_buffer(500);n=c.c_uint();end=time.monotonic()+6
        while len(actual)<len(pattern) and time.monotonic()<end:
            check(lib.h1net_tcp_read(client,id,len(actual),buffer,500,c.byref(n))==0);actual+=buffer.raw[:n.value]
            if not n.value:time.sleep(.005)
        check(bytes(actual)==pattern)
        for _ in range(200):
            value=info(id)
            if value.state==3:break
            time.sleep(.005)
        check(value.state==3 and value.received==value.delivered==length and value.accepted==value.sent==length and not value.rx_buffered and not value.tx_buffered)
        check(lib.h1net_tcp_close(client,id)==0);check(lib.h1net_tcp_get_info(client,id,c.byref(Info()))==-4 and lib.host_remote_status()==4)
        a=opened();b=opened();connected(a);connected(b);third=c.c_uint32();check(lib.h1net_tcp_open(client,b'127.0.0.1',port,1000,c.byref(third))==-4 and lib.host_remote_status()==2 and not third.value)
        lib.host_wifi(0)
        for _ in range(200):
            value=info(a)
            if value.state==4:break
            time.sleep(.005)
        check(value.state==4 and value.error==5);check(lib.h1net_tcp_close(client,a)==0);check(lib.h1net_tcp_close(client,b)==0);lib.host_wifi(1)
        invalid=c.c_uint32();check(lib.h1net_tcp_open(client,b'invalid/host',port,1000,c.byref(invalid))==-3 and not invalid.value)
        check(lib.h1net_tcp_read(client,id,0,buffer,501,c.byref(n))==-3)
    finally:
        stop.set();listener.close()
        for p in peers:
            try:p.shutdown(socket.SHUT_RDWR)
            except OSError:pass
        thread.join(1)
        for t in workers:t.join(1)
    report=dict(passed=True,checks=checks,physical_esp32=False,posix_socket_task_boundary=True,production_tcp_worker=True,production_c_client_and_wire=True,echo_bytes=length,
        partial_io=True,eof=True,backpressure=True,stale_token_rejected=True,two_streams=True,wifi_loss=True,
        source_sha256={str(p.relative_to(ROOT)):hashlib.sha256(p.read_bytes()).hexdigest() for p in sources},test_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (OUT/'esp-tcp-host.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS ESP TCP worker + C client:',checks,'checks;',length,'echo bytes; local POSIX boundary only')
if __name__=='__main__':main()
