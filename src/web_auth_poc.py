import hashlib
import hmac
import http.cookies
import secrets
import subprocess
import time
import urllib.parse
from http.server import BaseHTTPRequestHandler, HTTPServer

HOST = "0.0.0.0"
PORT = 8090
SECRET = b"deaddrop-web-poc-secret"
TTL_SECONDS = 30

SESSIONS = {}
CURRENT_CHALLENGE = None
CHALLENGE_EXPIRES = 0.0


def expected_token(challenge: str) -> str:
    return hmac.new(SECRET, challenge.encode("utf-8"), hashlib.sha256).hexdigest()[:8].upper()


def new_challenge() -> str:
    global CURRENT_CHALLENGE, CHALLENGE_EXPIRES
    CURRENT_CHALLENGE = secrets.token_hex(3).upper()
    CHALLENGE_EXPIRES = time.monotonic() + TTL_SECONDS
    return CURRENT_CHALLENGE


def listen_for_token(timeout_sec: int = 15) -> str:
    cmd = (
        f"timeout {timeout_sec} bash -c '"
        f"arecord -q -f S16_LE -r 44100 -c 1 -t raw | ./deaddrop decode -'"
    )
    proc = subprocess.run(["bash", "-c", cmd], capture_output=True, text=True)
    for line in reversed(proc.stdout.splitlines()):
        cleaned = "".join(ch for ch in line.strip() if ch.isalnum()).upper()
        if cleaned:
            return cleaned
    return ""


class AuthHandler(BaseHTTPRequestHandler):
    def get_session(self):
        cookie_hdr = self.headers.get("Cookie", "")
        jar = http.cookies.SimpleCookie()
        jar.load(cookie_hdr)
        if "dd_session" in jar:
            sid = jar["dd_session"].value
            if sid in SESSIONS and time.monotonic() < SESSIONS[sid]:
                return sid
        return None

    def send_html(self, html: str, status: int = 200, extra_headers=None):
        body = html.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        if extra_headers:
            for k, v in extra_headers:
                self.send_header(k, v)
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/dashboard":
            if not self.get_session():
                self.send_response(302)
                self.send_header("Location", "/")
                self.end_headers()
                return
            self.send_html(
                "<h2>Protected Service Unlocked</h2>"
                "<p>Authenticated via one-time DeadDrop-Audio challenge-response.</p>"
                "<a href='/logout'>Log out</a>"
            )
            return

        if self.path == "/logout":
            sid = self.get_session()
            if sid and sid in SESSIONS:
                del SESSIONS[sid]
            self.send_response(302)
            self.send_header("Location", "/")
            self.send_header("Set-Cookie", "dd_session=; Max-Age=0; Path=/")
            self.end_headers()
            return

        chl = new_challenge()
        exp = expected_token(chl)
        self.send_html(f"""
            <h2>DeadDrop-Audio Web Login Gate</h2>
            <p><b>Active Challenge:</b> <code>{chl}</code> (expires in {TTL_SECONDS}s)</p>
            <p><b>Demo Expected Response:</b> <code>{exp}</code></p>
            <p>Encode that response on your phone, click verify, and play the audio toward the PC mic.</p>
            <form method="POST" action="/verify">
                <button type="submit">Listen &amp; Verify Acoustic Token (15s)</button>
            </form>
        """)

    def do_POST(self):
        if self.path != "/verify":
            self.send_response(404)
            self.end_headers()
            return

        if not CURRENT_CHALLENGE or time.monotonic() > CHALLENGE_EXPIRES:
            self.send_html("<p>Challenge expired. <a href='/'>Try again</a></p>", status=400)
            return

        expected = expected_token(CURRENT_CHALLENGE)
        received = listen_for_token(timeout_sec=15)

        if received and hmac.compare_digest(received, expected):
            sid = secrets.token_hex(16)
            SESSIONS[sid] = time.monotonic() + 300
            self.send_response(302)
            self.send_header("Location", "/dashboard")
            self.send_header("Set-Cookie", f"dd_session={sid}; HttpOnly; Path=/")
            self.end_headers()
        else:
            self.send_html(
                f"<p>Access denied. Expected <code>{expected}</code>, got <code>{received or 'nothing'}</code>. "
                f"<a href='/'>Retry</a></p>",
                status=401,
            )


if __name__ == "__main__":
    print(f"[*] Web Login Gate listening on http://{HOST}:{PORT}")
    HTTPServer((HOST, PORT), AuthHandler).serve_forever()