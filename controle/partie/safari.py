"""Contrôle du navigateur fourni avec macOS via son pilote officiel."""
import json
import subprocess
import time
import urllib.request
from urllib.error import URLError, HTTPError

accueil = "http://127.0.0.1:8765/ricochet/"
pilote = subprocess.Popen(["safaridriver", "-p", "4444"])
session = ""


def commande(path, data=None, method=None):
    url = "http://127.0.0.1:4444" + session + path
    body = None if data is None else json.dumps(data).encode()
    req = urllib.request.Request(url, body, {"Content-Type": "application/json"}, method=method)
    try:
        with urllib.request.urlopen(req, timeout=100) as rep:
            return json.load(rep)["value"]
    except HTTPError as err:
        raise RuntimeError(err.read().decode()) from err


def js(source):
    return commande("/execute/sync", {"script":source, "args":[]})


def galerie():
    for _ in range(60):
        if commande("/url") == accueil and js("return document.readyState==='complete' && document.querySelectorAll('section a').length===2"):
            return
        time.sleep(0.5)
    raise RuntimeError([commande("/url"), js("return document.body.innerText.slice(0,200)")])


try:
    for tentative in range(30):
        try:
            commande("/status")
            break
        except URLError:
            time.sleep(0.5)
    info = commande("/session", {"capabilities":{"alwaysMatch":{"browserName":"Safari"}}})
    session = "/session/" + info["sessionId"]
    print("Safari", info["capabilities"]["browserVersion"], flush=True)
    commande("/url", {"url":accueil})
    galerie()
    for i, pret in enumerate(("window.__pret", "window.__scene && document.querySelector('#avis').hidden")):
        js(f"document.querySelectorAll('section a')[{i}].click()")
        for _ in range(120):
            if js("return !!(" + pret + ")"):
                break
            time.sleep(1)
        else:
            raise RuntimeError(js("return document.body.innerText.slice(0,300)"))
        print(commande("/title"), "première image", flush=True)
        actions = [{"type":t,"value":k} for k in ("\ue00c","\ue014","\ue007") for t in ("keyDown","keyUp")]
        commande("/actions", {"actions":[{"type":"key","id":"clavier","actions":actions}]})
        galerie()
        print("Retour au choix des jeux", flush=True)
finally:
    try:
        if session:
            commande("",method="DELETE")
    finally:
        pilote.terminate()
        pilote.wait()
