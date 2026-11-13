"""Serve the local game monitoring dashboard and its latest JSON state."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import json
import time
import webbrowser

ROOT = Path(__file__).resolve().parent.parent
STATE = ROOT / "BaseProject_SE" / "x64" / "Debug" / "monitor_state.json"
HOST, PORT = "127.0.0.1", 8765


class Handler(SimpleHTTPRequestHandler):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, directory=str(ROOT), **kwargs)

    def do_GET(self):
        if self.path.split("?", 1)[0] == "/api/state":
            try:
                if time.time() - STATE.stat().st_mtime > 2.5:
                    self.send_error(503, "Game telemetry has stopped updating")
                    return
                payload = STATE.read_bytes()
                json.loads(payload)
            except FileNotFoundError:
                self.send_error(503, "Game is not running or has not written monitor_state.json yet")
                return
            except (OSError, json.JSONDecodeError):
                self.send_error(503, "Game state JSON is not ready")
                return
            self.send_response(200)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(payload)))
            self.end_headers()
            self.wfile.write(payload)
            return
        if self.path == "/" or self.path.startswith("/?"):
            self.path = "/monitor/index.html"
        super().do_GET()


if __name__ == "__main__":
    url = f"http://{HOST}:{PORT}/"
    print(f"생명의 경작자 모니터링: {url}")
    print("게임을 실행한 뒤 이 페이지에서 NPC, 마을, 마물 상태를 확인하세요.")
    try:
        webbrowser.open(url)
    except Exception:
        pass
    ThreadingHTTPServer((HOST, PORT), Handler).serve_forever()
