"""Shows VitalGuard in a web browser.

Builds and copies the programs to the QNX virtual machine, then serves a page on
this laptop only. Each button runs a scenario on the VM and streams the
monitor's real output to the page.
"""
import json
import os
import subprocess
import sys
import threading
import webbrowser
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent
HOME = Path(os.environ["USERPROFILE"])
PORT = 8000
SCENARIOS = {"probe", "emergency", "unfixed", "crash", "freeze"}
PROGRAMS = ["monitor", "sensor", "ecg", "watchdog"]

SSH_OPTIONS = [
    "-i", str(HOME / ".ssh" / "qnxvm_ed25519"),
    "-o", f"UserKnownHostsFile={HOME / '.ssh' / 'qnxvm_known_hosts'}",
    "-o", "StrictHostKeyChecking=accept-new",
    "-o", "BatchMode=yes",
    "-o", "ConnectTimeout=10",
    "-o", "MACs=hmac-sha2-256-etm@openssh.com",
]

busy = threading.Lock()
target = ""


def find_vm():
    env_script = PROJECT / "qnxenv.bat"
    result = subprocess.run(
        f'call "{env_script}" && mkqnximage --getip',
        shell=True, cwd=HOME / "qnxvm", capture_output=True, text=True,
    )
    if result.returncode != 0 and result.stderr.strip():
        sys.exit(result.stderr.strip())
    lines = result.stdout.strip().splitlines()
    ip = lines[-1].strip() if lines else ""
    if result.returncode != 0 or ip.count(".") != 3:
        sys.exit("Could not find the VM. Is it running?")
    return f"root@{ip}"


def deploy():
    subprocess.run(["cmd", "/c", str(PROJECT / "build.bat")], check=True)
    subprocess.run(["ssh", *SSH_OPTIONS, target,
                    "slay -f watchdog ecg sensor monitor; "
                    "mkdir -p /data/vitalguard"])
    files = [str(PROJECT / "build" / name) for name in PROGRAMS]
    subprocess.run(["scp", *SSH_OPTIONS, *files, f"{target}:/data/vitalguard/"],
                   check=True)
    subprocess.run(["ssh", *SSH_OPTIONS, target,
                    "cd /data/vitalguard; chmod +x " + " ".join(PROGRAMS)],
                   check=True)


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/":
            page = (HERE / "index.html").read_bytes()
            self.send_response(200)
            self.send_header("Content-Type", "text/html; charset=utf-8")
            self.send_header("Content-Length", str(len(page)))
            self.end_headers()
            self.wfile.write(page)
        elif url.path == "/run":
            scenario = parse_qs(url.query).get("scenario", [""])[0]
            if scenario in SCENARIOS:
                self.stream(scenario)
            else:
                self.send_error(400, "Unknown scenario")
        else:
            self.send_error(404)

    def send_event(self, kind, text):
        data = json.dumps(text)
        self.wfile.write(f"event: {kind}\ndata: {data}\n\n".encode())
        self.wfile.flush()

    def stream(self, scenario):
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()
        if not busy.acquire(blocking=False):
            self.send_event("problem", "A scenario is already running.")
            return
        process = None
        try:
            command = (
                "slay -f watchdog ecg sensor monitor; cd /data/vitalguard; "
                f"./monitor & sleep 2; ./watchdog {scenario}; sleep 1; "
                "slay -f monitor; true"
            )
            process = subprocess.Popen(
                ["ssh", *SSH_OPTIONS, target, command],
                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                text=True, errors="replace",
            )
            for line in process.stdout:
                self.send_event("line", line.rstrip())
            if process.wait() == 0:
                self.send_event("done", "")
            else:
                self.send_event("problem", "Lost contact with the QNX machine.")
        except (BrokenPipeError, ConnectionError):
            pass  # the browser tab was closed
        finally:
            if process and process.poll() is None:
                process.kill()
            busy.release()

    def log_message(self, *args):
        pass  # keep the terminal quiet


if __name__ == "__main__":
    target = find_vm()
    deploy()
    server = ThreadingHTTPServer(("127.0.0.1", PORT), Handler)
    address = f"http://127.0.0.1:{PORT}/"
    print(f"Dashboard ready at {address}  (press Ctrl+C to stop)", flush=True)
    if "--no-browser" not in sys.argv:
        webbrowser.open(address)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
