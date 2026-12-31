"""Temporary, narrowly scoped phone controller. No device credentials on the public side."""
import argparse
import getpass
import hmac
import http.client
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import ipaddress
import json
from pathlib import Path
import re
import secrets
import shutil
import signal
import subprocess
import threading
import time
import sys

KEYS = frozenset("desktop timetable network files system environment motion weather power home back up down prev next brighter dimmer sync prev_week next_week mon tue wed thu fri sat sun week following".split())
PRIVATE = [ipaddress.ip_network(x) for x in ("192.168.0.0/16", "10.0.0.0/8", "172.16.0.0/12")]

def phone_page():
    page = (Path(__file__).resolve().parents[1] / "main/control.html").read_text()
    page = page.replace('<button data-k="ai">语音助手</button>','').replace('<button data-k="preferences">系统设置</button>','')
    page = page.replace("局域网控制", "临时远控").replace("连接 LeoOS", "远程连接课表")
    page = page.replace("长按 BOOT 键，输入屏幕上的 8 位控制码。仅在可信 Wi-Fi 下使用。",
                        "输入 Mac 当前显示的 24 位临时码。请勿输入设备 PIN 或 Wi-Fi 密码。")
    page = page.replace('pattern="[0-9]{8}"', 'pattern="[0-9]{24}"').replace('maxlength="8"', 'maxlength="24"')
    page = page.replace('data-k="menu">菜单', 'data-k="following">下周').replace('data-k="ok">确认','data-k="home">主页')
    page = page.replace('X-Control-Pin','X-Remote-Code').replace('letter-spacing:5px','letter-spacing:1px')
    page = page.replace("请等待 30 秒再试","请稍后再试").replace("控制码","临时码")
    page = page.replace('data-k="home">今天','data-k="week">本周').replace('data-k="week">本周课表','data-k="home">回到今天')
    return page.encode()

class Board:
    def __init__(self, ip, pin):
        addr = ipaddress.IPv4Address(ip)
        if not any(addr in net for net in PRIVATE) or not re.fullmatch(r"[0-9]{8}", pin):
            raise ValueError("请检查设备内网地址和 8 位 PIN")
        self.ip, self.pin = str(addr), pin

    def request(self, key=None):
        conn = http.client.HTTPConnection(self.ip, 80, timeout=4)
        try:
            conn.request("POST" if key else "GET", "/api/key" if key else "/api/status",
                         body=key, headers={"X-Control-Pin":self.pin,"Connection":"close"})
            r = conn.getresponse()
            if r.status != (202 if key else 200):
                raise ValueError("设备拒绝请求，请核对地址和控制码")
            data = json.loads(r.read(1024))
            if key:
                if data.get("queued") is not True:
                    raise ValueError("命令未入队")
                return {"queued":True}
            # Allow only the control fields. Never tunnel arbitrary board responses.
            page = data["page"]
            if page not in ("home","day","week","detail","settings"):
                raise ValueError("未知状态")
            result = {k:bool(data[k]) for k in ("screen","auto","ready","syncing")}
            app=data.get("app","timetable")
            if app not in ("desktop","timetable","network","files","ai","system","preferences","environment","motion","weather"):
                raise ValueError("未知应用")
            result.update(page=page,app=app,focus=int(data.get("focus",0)),brightness=int(data["brightness"]),
                          sd={"mounted":bool(data["sd"]["mounted"]),"total":0,"free":0})
            return result
        finally:
            conn.close()

class Bridge(ThreadingHTTPServer):
    daemon_threads = True
    def __init__(self, board, minutes=30):
        super().__init__(("127.0.0.1",0), Handler)
        self.board = board
        self.code = ''.join(secrets.choice('0123456789') for _ in range(24))
        self.until = time.monotonic()+minutes*60
        self.host = None
        self.gate = threading.Lock()
        self.last = 0
        self.page = phone_page()

class Handler(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass

    def reply(self,code,payload=b"",mime="application/json"):
        self.send_response(code)
        self.send_header("Cache-Control","no-store")
        self.send_header("Content-Type",mime)
        self.send_header("Content-Length",str(len(payload)))
        self.send_header("X-Content-Type-Options","nosniff")
        self.send_header("Referrer-Policy","no-referrer")
        self.send_header("Content-Security-Policy","default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'; form-action 'none'; base-uri 'none'")
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        b = self.server
        self.connection.settimeout(3)
        if not b.host or self.headers.get("Host") != b.host or time.monotonic()>=b.until:
            return self.reply(403)
        if self.headers.get("X-Forwarded-Proto") != "https":
            return self.reply(403)
        if (self.command,self.path)==("GET","/"):
            return self.reply(200,b.page,"text/html; charset=utf-8")
        if (self.command,self.path) not in (("GET","/api/status"),("POST","/api/key")):
            return self.reply(404)
        if self.headers.get("Origin","https://"+b.host) != "https://"+b.host:
            return self.reply(403)
        code = self.headers.get("X-Remote-Code","")
        if not code.isascii() or not hmac.compare_digest(code,b.code):
            return self.reply(401)
        key = None
        if self.command=="POST":
            n = self.headers.get("Content-Length","")
            if self.headers.get("Transfer-Encoding") or not re.fullmatch(r"[1-9]|1[0-6]",n):
                return self.reply(400)
            raw = self.rfile.read(int(n))
            if len(raw)!=int(n) or not raw.isascii() or raw.decode() not in KEYS:
                return self.reply(400)
            key = raw.decode()
        if not b.gate.acquire(False):
            return self.reply(503)
        try:
            if time.monotonic()>=b.until:
                return self.reply(403)
            if key and time.monotonic()-b.last<0.25:
                return self.reply(429)
            if key:
                b.last=time.monotonic()
            payload=json.dumps(b.board.request(key)).encode()
        except (OSError,ValueError,TypeError,KeyError,http.client.HTTPException):
            return self.reply(502)
        finally:
            b.gate.release()
        self.reply(202 if key else 200,payload)

    do_POST = do_GET

def tunnel(server):
    exe=shutil.which("cloudflared")
    if not exe:
        raise SystemExit("找不到 cloudflared")
    proc=subprocess.Popen([exe,"tunnel","--no-autoupdate","--protocol","http2","--url",
                           "http://127.0.0.1:%d"%server.server_port],
                          stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    ready=threading.Event()
    def watch():
        for line in proc.stdout:
            m=re.search(r"https://([a-z0-9-]+\.trycloudflare\.com)\b",line)
            if m: server.host=m.group(1)
            if server.host and "Registered tunnel connection" in line:
                ready.set()
    threading.Thread(target=watch,daemon=True).start()
    try:
        for _ in range(60):
            if ready.wait(1):return proc
            if proc.poll() is not None:break
        raise SystemExit("隧道未能连接，已停止。请检查网络和 cloudflared。")
    except BaseException:
        stop(proc)
        raise

def stop(proc):
    if proc.poll() is None:
        proc.terminate()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--ip")
    parser.add_argument("--minutes",type=int,default=30,choices=range(1,61),metavar="1..60")
    args=parser.parse_args()
    print("启动后将通过 Cloudflare 创建临时 HTTPS 地址。仅将地址和临时码用于自己的手机。")
    ip=args.ip or input("长按 BOOT，输入屏幕上的设备 IP（不含 http://） ").strip()
    board=Board(ip,getpass.getpass("设备 8 位 PIN（输入时不显示） ").strip())
    board.request()
    with Bridge(board,args.minutes) as server:
        proc=tunnel(server)
        try:
            print("手机访问 https://"+server.host,flush=True)
            qr=Path(__file__).with_name("terminal_qr.swift")
            if sys.stdout.isatty() and qr.exists() and shutil.which("swift"):
                try:
                    subprocess.run(["swift",str(qr),"https://"+server.host],timeout=12,stderr=subprocess.DEVNULL)
                except (OSError,subprocess.TimeoutExpired):
                    pass
            print("本次临时码",server.code)
            print("请保持 Mac 联网且不休眠。约 %d 分钟后自动停止，按 Ctrl+C 可提前停止。"%args.minutes,flush=True)
            server.timeout=.5
            while time.monotonic()<server.until and proc.poll() is None:
                server.handle_request()
        finally:
            server.until=0
            stop(proc)
            print("远控已停止，临时码已失效。")

if __name__=="__main__":
    def interrupt(*args): raise KeyboardInterrupt
    signal.signal(signal.SIGTERM,interrupt)
    signal.signal(signal.SIGHUP,interrupt)
    try:main()
    except KeyboardInterrupt:pass
    except (OSError,ValueError,KeyError,http.client.HTTPException):
        raise SystemExit("连接失败，请核对内网地址、PIN 和 Wi-Fi。")
