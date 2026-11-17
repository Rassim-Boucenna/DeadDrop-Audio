import http.server
import urllib.parse
import subprocess
import os

PORT = 8080
WAV_FILENAME = "mobile_custom.wav"

HTML_PAGE = """<!DOCTYPE html>
<html>
<head>
    <meta charset="utf-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>DeadDrop-Audio Encoder</title>
    <style>
        body { font-family: sans-serif; background: #121212; color: #e0e0e0; padding: 20px; text-align: center; }
        .card { background: #1e1e1e; padding: 20px; border-radius: 12px; max-width: 400px; margin: auto; box-shadow: 0 4px 10px rgba(0,0,0,0.5); }
        input[type="text"] { width: 90%; padding: 12px; margin: 10px 0; border-radius: 6px; border: 1px solid #444; background: #2a2a2a; color: #fff; font-size: 16px; }
        button { background: #4CAF50; color: white; border: none; padding: 12px 20px; font-size: 16px; border-radius: 6px; cursor: pointer; width: 100%; margin-top: 10px; }
        button:active { background: #45a049; }
        .success { color: #4CAF50; margin-top: 15px; font-weight: bold; }
        audio { width: 100%; margin-top: 15px; }
    </style>
</head>
<body>
    <div class="card">
        <h2>DeadDrop-Audio</h2>
        <p>Générateur de message Air-Gap</p>
        <form method="POST">
            <input type="text" name="message" placeholder="Votre message secret..." required value="%s">
            <br>
            <input type="text" name="key" placeholder="Mot de passe optionnel (--key)" value="%s">
            <br>
            <button type="submit">Générer & Émettre le WAV</button>
        </form>
        %s
    </div>
</body>
</html>
"""

class DeaddropHandler(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header("Content-type", "text/html; charset=utf-8")
        self.end_headers()
        content = HTML_PAGE % ("", "", "")
        self.wfile.write(content.encode("utf-8"))

    def do_POST(self):
        content_length = int(self.headers['Content-Length'])
        post_data = self.rfile.read(content_length).decode('utf-8')
        params = urllib.parse.parse_qs(post_data)
        
        message = params.get('message', [''])[0]
        key = params.get('key', [''])[0]

        # Construction de la commande ['./deaddrop', 'encode', message, WAV_FILENAME, ...]
        cmd = ["./deaddrop", "encode", message, WAV_FILENAME]
        if key:
            cmd.extend(["--key", key])

        # Exécution de l'encodeur C
        result = subprocess.run(cmd, capture_output=True, text=True)
        
        msg_status = ""
        if result.returncode == 0:
            msg_status = f"""
                <div class=\"success\">✓ Fichier généré avec succès !</div>
                <audio controls autoplay src=\"/{WAV_FILENAME}?t={os.path.exists(WAV_FILENAME) and os.path.getmtime(WAV_FILENAME)}\"></audio>
                <p><a href=\"/{WAV_FILENAME}\" download style=\"color: #4CAF50;\">Télécharger le fichier .wav</a></p>
            """
        else:
            msg_status = f"<div style=\"color: #f44336;\">Erreur : {result.stderr}</div>"

        self.send_response(200)
        self.send_header("Content-type", "text/html; charset=utf-8")
        self.end_headers()
        content = HTML_PAGE % (message, key, msg_status)
        self.wfile.write(content.encode("utf-8"))

if __name__ == "__main__":
    server_address = ('192.168.1.94', PORT)  # Forcé sur l'IP Wi-Fi au lieu de 0.0.0.0
    httpd = http.server.HTTPServer(server_address, DeaddropHandler)
    print(f"[*] Serveur Web DeadDrop actif sur http://192.168.1.94:{PORT}")
    httpd.serve_forever()