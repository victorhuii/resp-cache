import concurrent.futures,socket,subprocess,time,unittest
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def encode(*args):
 args=[x if isinstance(x,bytes) else str(x).encode() for x in args];return b'*'+str(len(args)).encode()+b'\r\n'+b''.join(b'$'+str(len(x)).encode()+b'\r\n'+x+b'\r\n' for x in args)
def read(f):
 line=f.readline();kind=line[:1];value=line[1:-2]
 if kind==b'$':
  n=int(value)
  if n==-1:return None
  body=f.read(n);assert f.read(2)==b'\r\n';return body
 if kind==b':':return int(value)
 if kind==b'-':return ('error',value)
 assert kind==b'+',line
 return value
class Tests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.p=subprocess.Popen([str(ROOT/'build/server'),'0'],stdout=subprocess.PIPE,text=True);cls.port=int(cls.p.stdout.readline().split()[1])
 @classmethod
 def tearDownClass(cls):cls.p.terminate();cls.p.wait();cls.p.stdout.close()
 def connect(self):return socket.create_connection(('127.0.0.1',self.port),timeout=3)
 def call(self,*args):
  with self.connect() as s:
   s.sendall(encode(*args))
   with s.makefile('rb') as f:return read(f)
 def test_fragmentation_pipeline_binary_and_halfclose(self):
  with self.connect() as s:
   raw=encode('SET',b'key\0x',b'v\0\r\nx')+encode('GET',b'key\0x')+encode('PING')
   for i in range(0,len(raw),3):s.sendall(raw[i:i+3])
   s.shutdown(socket.SHUT_WR)
   with s.makefile('rb') as f:self.assertEqual([read(f),read(f),read(f)],[b'OK',b'v\0\r\nx',b'PONG'])
 def test_expiry_and_overwrite_clears_ttl(self):
  self.assertEqual(self.call('SET','expiry','value','PX','80'),b'OK');self.assertGreaterEqual(self.call('PTTL','expiry'),0);time.sleep(.12);self.assertIsNone(self.call('GET','expiry'));self.assertEqual(self.call('PTTL','expiry'),-2)
  self.call('SET','persist','x','PX',1000);self.call('SET','persist','y');self.assertEqual(self.call('PTTL','persist'),-1);self.assertEqual(self.call('EXPIRE','persist',0),1);self.assertIsNone(self.call('GET','persist'))
 def test_active_expiry_without_reads(self):
  before=self.call('DBSIZE');self.call('SET','active','x','PX',30);time.sleep(.9);self.assertEqual(self.call('DBSIZE'),before)
 def test_malformed_and_expiry_validation(self):
  for port in ['invalid','-1','65536','999999999999999999999999']:
   self.assertEqual(subprocess.run([str(ROOT/'build/server'),port],capture_output=True).returncode,2)
  for raw in [b'*0\r\n',b'*1\r\n$999999\r\n',b'*1\r\n$-1\r\n',b'bad\r\n']:
   with self.connect() as s:
    s.sendall(raw)
    with s.makefile('rb') as f:self.assertEqual(read(f)[0],'error')
  for ttl in ['0','-1','18446744073709551616']:
   self.assertEqual(self.call('SET','bad','x','PX',ttl)[0],'error')
 def test_concurrent_clients_and_slow_reader(self):
  slow=self.connect();slow.sendall(encode('ECHO',b'x'*16000)*20)
  def run(i):
   with self.connect() as s:
    s.sendall(encode('SET','c'+str(i),i)+encode('GET','c'+str(i)))
    with s.makefile('rb') as f:return read(f),read(f)
  try:
   with concurrent.futures.ThreadPoolExecutor(max_workers=24) as pool:self.assertEqual(list(pool.map(run,range(80))),[(b'OK',str(i).encode()) for i in range(80)])
  finally:slow.close()
