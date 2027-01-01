"""Types explicites pour ne pas dépendre du registre Windows."""
from http.server import SimpleHTTPRequestHandler, ThreadingHTTPServer
import os


class Fichiers(SimpleHTTPRequestHandler):
    protocol_version = 'HTTP/1.1'
    extensions_map = {
        '.js': 'text/javascript', '.mjs': 'text/javascript',
        '.html': 'text/html', '.css': 'text/css', '.json': 'application/json',
        '.glb': 'model/gltf-binary', '.wav': 'audio/wav',
    }


os.chdir('public')
with ThreadingHTTPServer(('127.0.0.1', 8765), Fichiers) as serveur:
    serveur.serve_forever()
