import http.server
import urllib.parse
import subprocess
import os

PORT = 8080
WAV_FILENAME = "mobile_custom.wav"

def get_html(message="", key="", msg_status=""):
    return f"""<!DOCTYPE html>
<html>
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>DeadDrop-Audio</title>
    <style>
        body {{ font-family: sans-serif; background: #121212; color: #e0e0e0; padding: 20px; text-align: center; }}
        .card {{ background: #1e1e1e; padding: 20px; border-radius: 12px; max-width: 400px; margin: auto; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }}
        input[type="text"] {{ width: 90%; padding: 12px; margin: 10px 0; border-radius: 6px; border: 1px solid #444; background: #2a2a2a; color: #fff; font-size: 16px; }}
        button {{ background: #4CAF50; color: white; border: none; padding: 12px 20px; font-size: 16px; border-radius: 6px; cursor: pointer; width: 100%; margin-top: 10px; }}
        button:active {{ background: #45a049; }}
        .success {{ color: #4CAF50; margin-top: 15px; font-weight: bold; }}
        audio {{ width: 100%; margin-top: 15px; }}
    </style>
</head>
<body>
    <div class="card">
        <h2>DeadDrop-Audio</h2>
        <p>Générateur Air-Gap Mobile</p>
        <form method="POST">
            <input type="text" name="message" placeholder="Votre message..." required value="{message}">
            <br>
            <input type="text" name="key" placeholder="Mot de passe optionnel" value="{key}">
            <br>
            <button type="submit">Générer & Préparer le WAV</button>
        </form>
        {msg_status}
    </div>
</body>
</html>
"""

class DeaddropHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        # Permet au navigateur de télécharger ou lire directement le fichier .wav généré
        if self.path.startswith(f"/{WAV_FILENAME}"):
            if os.path.exists(WAV_FILENAME):
                self.send_response(200)
                self.send_header("Content-type", "audio/wav")
                self.end_headers()
                with open(WAV_FILENAME, "rb") as f:
                    self.wfile.write(f.read())
                return
        
        self.send_response(200)
        self.send_header("Content-type", "text/html; charset=utf-8")
        self.end_headers()
        self.wfile.write(get_html().encode("utf-8"))

    def do_POST(self):
        content_length = int(self.headers['Content-Length'])
        post_data = self.rfile.read(content_length).decode('utf-8')
        params = urllib.parse.parse_qs(post_data)
        
        message = params.get('message', [''])[0]
        key = params.get('key', [''])[0]

        cmd = ["./deaddrop", "encode", message, WAV_FILENAME]
        if key:
            cmd.extend(["--key", key])

        result = subprocess.run(cmd, capture_output=True, text=True)
        
        msg_status = ""
        if result.returncode == 0 and os.path.exists(WAV_FILENAME):
            size = os.path.getsize(WAV_FILENAME)
            timestamp = os.path.getmtime(WAV_FILENAME)
            # Ajout d'un lecteur audio natif pointant vers le fichier WAV propre
            msg_status = f"""
                <div class="success">✓ Fichier généré ({size} octets) !</div>
                <audio controls src="/{WAV_FILENAME}?t={timestamp}"></audio>
                <p><a href="/{WAV_FILENAME}" download="{WAV_FILENAME}" style="color: #4CAF50;">Télécharger le fichier .wav</a></p>
            """
        else:
            msg_status = f"<div style=\"color: #f44336;\">Erreur : {result.stderr or 'Inconnue'}</div>"

        self.send_response(200)
        self.send_header("Content-type", "text/html; charset=utf-8")
        self.end_headers()
        self.wfile.write(get_html(message, key, msg_status).encode("utf-8"))

if __name__ == "__main__":
    server_address = ('0.0.0.0', PORT)
    httpd = http.server.HTTPServer(server_address, DeaddropHandler)
    print(f"[*] Serveur web actif sur le port {PORT}")
    httpd.serve_forever()