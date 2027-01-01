"""Synthèse originale du salon, sans fichier d'entrée. NumPy, SciPy et FFmpeg."""

from hashlib import sha256
from pathlib import Path
import subprocess
import sys
import numpy as np
from scipy.signal import butter, sosfilt

R = 44100
BOUCLES = {
    # Durée, bas du spectre, haut du spectre, bulles par seconde, modulation
    "mousse": (6, 750, 8900, 160, 1.7),
    "eponge": (12, 340, 7900, 50, 0.9),
    "creme": (12, 180, 6400, 23, 0.73),
    "decolle": (12, 1000, 9800, 84, 1.15),
    "rouleau": (12, 84, 500, 0, 2.4),
    "ambiance": (20, 85, 460, 0, 0.12),
}
BREFS = {
    "goutte": (0.71, 490),
    "goutte-2": (0.35, 185),
    "plop": (0.12, 820),
    "plop-2": (0.30, 690),
    "pate": (0.60, 6100),
    "pate-2": (0.60, 8100),
    "pose": (0.53, 470),
    "pose-2": (0.47, 580),
    "arrache": (0.42, 9000),
    "eclat": (2.4, 2750),
    "ronron": (2.6, 24),
}


def synthese(nom):
    rng = np.random.default_rng(int(sha256(nom.encode()).hexdigest()[:12], 16))
    duree = (BOUCLES.get(nom) or BREFS[nom])[0]
    t = np.arange(round(duree * R)) / R
    tau = 2 * np.pi

    def bruit(bas, haut):
        filtre = butter(3, [bas, haut], fs=R, btype="bandpass", output="sos")
        x = sosfilt(filtre, rng.standard_normal(len(t)))
        return x / x.std()

    def vibration(f, amortissement):
        return np.sin(tau * f * t) * np.exp(-t / amortissement)

    if nom in BOUCLES:
        _, bas, haut, densite, mouvement = BOUCLES[nom]
        x = bruit(bas, haut)
        x *= 1 + 0.11 * np.sin(tau * mouvement * t) + 0.05 * np.tanh(bruit(0.3, 5))
        if densite:
            for debut in rng.integers(0, len(t) - 1600, int(duree * densite)):
                f = rng.uniform(bas, haut)
                a = t[:1600]
                bulle = np.sin(tau * f * a * (1 + 4 * a)) * np.exp(
                    -a / rng.uniform(0.001, 0.008)
                )
                x[debut : debut + len(a)] += rng.uniform(0.25, 2.4) * bulle
        elif nom == "rouleau":
            x += 0.35 * bruit(300, 880) * (1 + np.sin(tau * 5.2 * t))
        else:
            x += 0.06 * bruit(1100, 4100)
        x = 3 * np.tanh(x / 3)
    else:
        _, f = BREFS[nom]
        if nom.startswith(("plop", "goutte")):
            x = vibration(f * (1 + 0.4 * t / duree), duree / 7)
            x += 0.14 * vibration(1.7 * f, duree / 9) + 0.08 * bruit(
                900, 4800
            ) * np.exp(-240 * t)
        elif nom.startswith("pose"):
            x = vibration(f, 0.034) + 0.36 * vibration(1.62 * f, 0.05)
            x += 0.17 * bruit(110, 2200) * np.exp(-90 * t)
        elif nom == "ronron":
            phase = tau * f * t + 0.9 * np.sin(tau * 1.1 * t)
            x = (bruit(75, 740) + 0.4 * np.sin(phase * 5)) * (
                0.15 + (0.5 + 0.5 * np.cos(phase)) ** 3
            )
            x *= 0.8 + 0.2 * np.sin(tau * 0.71 * t)
        elif nom == "eclat":
            # Résonances simultanées d’un choc sur le verre.
            x = (
                vibration(f, 0.32)
                + 0.53 * vibration(f * 1.54, 0.18)
                + 0.24 * vibration(f * 2.35, 0.1)
            )
        else:
            duree_choc = 0.029 if nom == "arrache" else 0.13
            x = (
                bruit(290, f)
                * (1 + 0.4 * np.tanh(bruit(8, 50)))
                * np.exp(-t / duree_choc)
            )
            x += 0.4 * vibration(135 + 100 * t, 0.09)
    attaque, fin = (0.35, 0.6) if nom == "ronron" else (0.0015, 0.028)
    x *= np.sin(np.minimum(1, t / attaque) * np.pi / 2) ** 2
    x *= np.sin(np.minimum(1, (duree - t) / fin) * np.pi / 2) ** 2
    gain = 0.47 / np.max(np.abs(x))
    if nom in BOUCLES or nom == "ronron":
        db = {"ambiance": -30, "ronron": -24}.get(nom, -27)
        gain = min(gain, 10 ** (db / 20) / np.sqrt(np.mean(x * x)))
    return (gain * x).astype("<f4")


def fabriquer(dossier):
    dossier.mkdir()
    for nom in [*BOUCLES, *BREFS]:
        onde = synthese(nom)
        fichier = dossier / (nom + ".mp3")
        commande = ["ffmpeg", "-v", "error", "-nostdin", "-threads", "1"]
        subprocess.run(
            commande
            + [
                "-f",
                "f32le",
                "-ar",
                str(R),
                "-ac",
                "1",
                "-i",
                "pipe:0",
                "-map_metadata",
                "-1",
                "-b:a",
                "96k",
                str(fichier),
            ],
            input=onde.tobytes(),
            check=True,
        )
        brut = subprocess.check_output(
            commande + ["-i", str(fichier), "-f", "f32le", "pipe:1"]
        )
        x = np.frombuffer(brut, "<f4")
        rms = 10 * np.log10(np.mean(x * x))
        assert len(x) == len(onde) and np.max(np.abs(x)) < 0.65 and -45 < rms < -10
        print(
            nom,
            len(x) / R,
            round(rms, 1),
            round(np.max(np.abs(x)), 3),
            sha256(fichier.read_bytes()).hexdigest(),
        )


if __name__ == "__main__":
    fabriquer(Path(sys.argv[1]))
