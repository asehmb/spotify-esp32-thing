#!/usr/bin/env python3
"""One-time Spotify refresh-token helper (runs on your computer).

Spotify now requires HTTPS redirect URIs, except for loopback addresses
(http://127.0.0.1:PORT/...). Since the ESP32 lives on your LAN it can't receive
a loopback redirect, so we do the one-time OAuth exchange here on the machine
that opens the browser, then you paste the resulting refresh token into
include/secrets.h.

Usage:
    python3 tools/get_refresh_token.py

Steps performed:
    1. Reads CLIENT_ID / CLIENT_SECRET from include/secrets.h if available,
       otherwise prompts for them.
    2. Opens your browser to the Spotify authorize page.
    3. Captures the redirect on http://127.0.0.1:8888/callback.
    4. Exchanges the code and prints your refresh token.

Spotify dashboard setup (one time):
    Add this EXACT Redirect URI to your app:
        http://127.0.0.1:8888/callback
"""

import base64
import http.server
import json
import os
import re
import sys
import threading
import urllib.parse
import urllib.request
import webbrowser

PORT = 8888
REDIRECT_URI = f"http://127.0.0.1:{PORT}/callback"
SCOPES = "user-read-playback-state user-read-currently-playing user-modify-playback-state"

SECRETS_PATH = os.path.join(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
    "include",
    "secrets.h",
)

_auth_code = {"code": None, "error": None}
_done = threading.Event()


def read_from_secrets():
    """Best-effort parse of CLIENT_ID / CLIENT_SECRET from include/secrets.h."""
    client_id = client_secret = None
    if not os.path.exists(SECRETS_PATH):
        return None, None
    try:
        with open(SECRETS_PATH, "r") as f:
            text = f.read()
    except OSError:
        return None, None

    def grab(name):
        m = re.search(r'#define\s+%s\s+"([^"]*)"' % name, text)
        return m.group(1) if m else None

    client_id = grab("SPOTIFY_CLIENT_ID")
    client_secret = grab("SPOTIFY_CLIENT_SECRET")
    placeholders = {"", "your-spotify-client-id", "your-spotify-client-secret"}
    if client_id in placeholders:
        client_id = None
    if client_secret in placeholders:
        client_secret = None
    return client_id, client_secret


class CallbackHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        parsed = urllib.parse.urlparse(self.path)
        if parsed.path != "/callback":
            self.send_response(404)
            self.end_headers()
            return

        params = urllib.parse.parse_qs(parsed.query)
        _auth_code["code"] = params.get("code", [None])[0]
        _auth_code["error"] = params.get("error", [None])[0]

        self.send_response(200)
        self.send_header("Content-Type", "text/html; charset=utf-8")
        self.end_headers()
        if _auth_code["code"]:
            msg = "Authorization complete. You can close this tab and return to the terminal."
        else:
            msg = "Authorization failed: %s" % _auth_code["error"]
        self.wfile.write(
            ("<html><body style='font-family:sans-serif;max-width:480px;"
             "margin:40px auto;text-align:center'><h2>ESP32 Spotify Controller</h2>"
             "<p>%s</p></body></html>" % msg).encode("utf-8")
        )
        _done.set()

    def log_message(self, *args):
        pass  # silence the default request logging


def exchange_code(client_id, client_secret, code):
    data = urllib.parse.urlencode({
        "grant_type": "authorization_code",
        "code": code,
        "redirect_uri": REDIRECT_URI,
    }).encode()

    auth = base64.b64encode(f"{client_id}:{client_secret}".encode()).decode()
    req = urllib.request.Request(
        "https://accounts.spotify.com/api/token",
        data=data,
        headers={
            "Authorization": f"Basic {auth}",
            "Content-Type": "application/x-www-form-urlencoded",
        },
    )
    with urllib.request.urlopen(req) as resp:
        return json.loads(resp.read().decode())


def main():
    client_id, client_secret = read_from_secrets()
    if client_id and client_secret:
        print(f"Using CLIENT_ID from {SECRETS_PATH}")
    else:
        print("Enter your Spotify app credentials "
              "(from https://developer.spotify.com/dashboard).")
        client_id = client_id or input("CLIENT_ID: ").strip()
        client_secret = client_secret or input("CLIENT_SECRET: ").strip()

    if not client_id or not client_secret:
        print("Missing client id/secret. Aborting.", file=sys.stderr)
        sys.exit(1)

    print("\nMake sure this EXACT Redirect URI is added to your Spotify app:")
    print(f"    {REDIRECT_URI}\n")

    authorize_url = "https://accounts.spotify.com/authorize?" + urllib.parse.urlencode({
        "client_id": client_id,
        "response_type": "code",
        "redirect_uri": REDIRECT_URI,
        "scope": SCOPES,
    })

    server = http.server.HTTPServer(("127.0.0.1", PORT), CallbackHandler)
    threading.Thread(target=server.serve_forever, daemon=True).start()

    print("Opening your browser to authorize... If it doesn't open, visit:\n")
    print(authorize_url + "\n")
    try:
        webbrowser.open(authorize_url)
    except Exception:
        pass

    if not _done.wait(timeout=300):
        print("Timed out waiting for authorization.", file=sys.stderr)
        sys.exit(1)
    server.shutdown()

    if _auth_code["error"] or not _auth_code["code"]:
        print(f"Authorization failed: {_auth_code['error']}", file=sys.stderr)
        sys.exit(1)

    print("Exchanging authorization code for tokens...")
    try:
        tokens = exchange_code(client_id, client_secret, _auth_code["code"])
    except urllib.error.HTTPError as e:
        print("Token exchange failed:", e.read().decode(), file=sys.stderr)
        sys.exit(1)

    refresh_token = tokens.get("refresh_token")
    if not refresh_token:
        print("No refresh token returned:", tokens, file=sys.stderr)
        sys.exit(1)

    print("\n================ REFRESH TOKEN ================")
    print(refresh_token)
    print("===============================================")
    print("Paste this into SPOTIFY_REFRESH_TOKEN in include/secrets.h")


if __name__ == "__main__":
    main()
