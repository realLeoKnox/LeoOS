import http.client
import sys
import threading
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
from remote_bridge import Bridge,Board

class Sim:
    def __init__(self):self.calls=[]
    def request(self,k):
        self.calls.append(k)
        return {"queued":True}

class TestBridge(unittest.TestCase):
    def setUp(self):
        self.b=Bridge(Sim())
        self.b.host="device.example"
        threading.Thread(target=self.b.serve_forever,kwargs={"poll_interval":.01},daemon=True).start()
    def tearDown(self):
        self.b.shutdown()
        self.b.server_close()
    def call(self,path="/api/status",body=None,**headers):
        h={"X-Remote-Code":self.b.code,"X-Forwarded-Proto":"https","Host":self.b.host}
        h.update(headers)
        c=http.client.HTTPConnection(*self.b.server_address,timeout=3)
        try:
            c.request("GET" if body is None else "POST",path,body,headers=h)
            r=c.getresponse()
            return r.status,r.read()
        finally:c.close()
    def test_page(self):
        status,data=self.call("/")
        self.assertEqual(status,200)
        self.assertNotIn(self.b.code.encode(),data)
        self.assertNotIn(b"X-Control-Pin",data)
        self.assertIn(b'pattern="[0-9]{24}"',data)
        self.assertNotIn(b'data-k="ok"',data)
        self.assertIn(b'data-k="desktop"',data)
        self.assertNotIn(b'data-k="preferences"',data)
        self.assertNotIn(b'data-k="ai"',data)
    def test_apps(self):
        for key in ("ai","preferences","join","setup"):
            self.assertEqual(self.call("/api/key",key)[0],400)
        self.assertEqual(self.call("/api/key","network")[0],202)
        self.assertEqual(self.b.board.calls,["network"])
    def test_reject(self):
        for header,want in [({"Host":"other.example"},403),({"Origin":"https://other.example"},403),
                            ({"X-Remote-Code":"bad"},401),({"X-Forwarded-Proto":"http"},403)]:
            self.assertEqual(self.call(**header)[0],want)
        for path,body,status in [("/join","bad",404),("/api/key","menu",400),("/api/key","ok",400),
                                 ("/api/key","power\0",400),("/api/key","a"*90,400),("/api/key",None,404)]:
            self.assertEqual(self.call(path,body)[0],status)
        self.assertFalse(self.b.board.calls)
    def test_control(self):
        self.assertEqual(self.call()[0],200)
        self.assertEqual(self.call("/api/key","week")[0],202)
        self.assertEqual(self.call("/api/key","home")[0],429)
        self.b.until=0
        self.assertEqual(self.call()[0],403)
        self.assertEqual(self.b.board.calls,[None,"week"])
    def test_ip(self):
        for address in ["127.0.0.1","example.com","169.254.169.254","8.8.8.8"]:
            with self.assertRaises(ValueError):Board(address,"12345678")
if __name__=="__main__":unittest.main()
