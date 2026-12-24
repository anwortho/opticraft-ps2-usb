#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
OptiCraft Heritage (Minecraft 1.2.5) - Legal builder for the .pak files.

This script distributes NO Mojang/Microsoft asset. When you run it, it does
exactly what the official Minecraft launcher does:

  1. Queries Mojang's public API
       https://piston-meta.mojang.com/mc/game/version_manifest_v2.json
     finds version 1.2.5 and downloads its JSON. From there, with SHA-1:
       * the official client.jar (textures/lang/text sounds in 1.2.5 lived
         inside the jar), and
       * the "pre-1.6" asset index (the .ogg sound/music files, which in
         1.2.5 were downloaded separately).
  2. Verifies the SHA-1 of every download against Mojang's manifest.
  3. Converts those files to the format used by the PS2 112.0 USB build:
       * jar textures/texts          -> assets/... exactly as in the jar
       * newsound/*.ogg, sound/*.ogg -> resources/.../*.adp
           (SPU2-ADPCM mono 22050 Hz, own encoder in this file;
            the APCM format written by PS2SDK's adpenc)
       * music/*.ogg, newmusic/*.ogg and streaming/*.mus -> *.pcm
           (raw s16 PCM mono 22050 Hz, as Ps2MusicStream reads it)
     The .mus files are "encrypted" with Minecraft's historical rolling
     XOR (MusInputStream); they are decrypted the same way as in the
     original game before decoding with ffmpeg.
  4. Adds the OptiCraft Heritage difference from this repo's diff/ folder
     (skins, new menu, tutorial world, irx/, legacy sounds, panoramas,
     newfeatures.pak and proto.pak). The /gui/gui.png button art always
     comes from client.jar (classic 1.2.5 look); any diff override is
     skipped. diff/ contains
     no Mojang file: only entries that cannot be reproduced from Mojang's
     API (see diff/MANIFEST.txt). If diff/ is not next to the script (e.g.
     only this .py was shared), the missing files are downloaded from the
     public GitHub repo, verifying each SHA-256 against its
     diff/MANIFEST.txt; existing local files are never overwritten. This
     can be disabled with --no-download-diff / the window checkbox.
  5. Packs everything in MCPK format (same as make_pak.py):
     assets.pak (required), newfeatures.pak and proto.pak.

Before building, the script asks you to confirm that you own a legitimately
licensed copy of Minecraft. That license is required to continue and to use
the generated .pak files.

Usage:
  * Classic Windows-style GUI (tkinter):
        python build_assets_gui.py
        python build_assets_gui.py --gui
    On Windows there is also build_assets.bat (double-click).
  * Console:
        python build_assets_gui.py --cli --out ./salida
        python build_assets_gui.py --cli --out ./salida --only assets.pak
        python build_assets_gui.py --cli --ffmpeg C:fmpeginfmpeg.exe

Requirements: Python 3.9+ and ffmpeg (on PATH, with imageio-ffmpeg as a
fallback, or pass the path in the GUI / with --ffmpeg).
Mojang downloads are cached in cache/ next to this script and reused when
the SHA-1 matches; no Mojang file stays in the repository.

Code license: MIT (see LICENSE). The original Minecraft assets belong to
Mojang/Microsoft and are governed by their EULA; using the generated .pak
files requires a legitimate copy of Minecraft.
"""

import argparse
import array
import concurrent.futures
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import urllib.parse
import urllib.request
import urllib.error
import wave
import zipfile

# --------------------------------------------------------------------------
# Constantes del formato y de la version
# --------------------------------------------------------------------------

MC_VERSION = "1.2.5"
VERSION_MANIFEST_URL = "https://piston-meta.mojang.com/mc/game/version_manifest_v2.json"
OBJECTS_BASE_URL = "https://resources.download.minecraft.net"
# Repo publico de OptiCraft Heritage con la diferencia (diff/). Se usa
# solo si la carpeta diff/ local no esta o esta incompleta, para que
# compartir este .py solo tambien funcione. El MANIFEST.txt del repo
# trae el SHA-256 de cada archivo para verificar lo descargado.
DIFF_REPO_RAW_BASE = "https://raw.githubusercontent.com/erluza/ocheritage-125-assets/main"
USER_AGENT = "OptiCraft-Heritage-1.2.5-assets-builder/1.0"
SAMPLE_RATE = 22050

PAK_MAGIC = b"MCPK"
PAK_VERSION = 1
PAK_HEADER_BYTES = 32
PAK_ENTRY_BYTES = 16

# Alineacion de datos de cada .pak tal cual viene en la build 112.0 USB
# (assets/newfeatures usan 64, como make_pak.py; proto.pak usa 16).
PAK_ALIGN = {"assets.pak": 64, "newfeatures.pak": 64, "proto.pak": 16}
# Cantidad de entradas de cada .pak en la build 112.0 USB (verificacion).
PAK_EXPECTED_ENTRIES = {"assets.pak": 837, "newfeatures.pak": 23, "proto.pak": 27}

# Igual que el make_pak.py del proyecto: el tutorial se abre read-only
# desde el pak, asi que su lock de sesion y backups quedan fuera.
PAK_EXCLUDED_PREFIXES = (
    "assets/legacy/tutorial/session.lock",
    "assets/legacy/tutorial/level.dat_old",
    "assets/legacy/tutorial/level.dat_mcr",
)

# Archivos sin los cuales el jar no puede ser el cliente 1.2.5.
JAR_REQUIRED = ("terrain.png", "gui/gui.png", "gui/items.png", "gui/icons.png",
                "font/default.png", "mob/char.png", "particles.png")
# Codigo/librerias del jar: nunca son assets del juego.
JAR_SKIP_PREFIXES = ("META-INF/", "net/", "com/", "paulscode/", "org/", "argo/", "javax/")

# El indice "pre-1.6" es compartido por todas las releases 1.2.x-1.5.x, asi
# que trae objetos que se agregaron DESPUES de la 1.2.5 (gatos/golem de
# hierro y los sonidos de zombie de la 1.4, el disco "where are we now").
# La build OptiCraft no los incluye; se excluyen para conformar el mismo
# assets.pak (250 newsound en vez de 283, 12 streaming en vez de 13).
EXCLUDED_NEWSOUND = {
    "mob/cat/hiss1", "mob/cat/hiss2", "mob/cat/hiss3",
    "mob/cat/hitt1", "mob/cat/hitt2", "mob/cat/hitt3",
    "mob/cat/meow1", "mob/cat/meow2", "mob/cat/meow3", "mob/cat/meow4",
    "mob/cat/purr1", "mob/cat/purr2", "mob/cat/purr3",
    "mob/cat/purreow1", "mob/cat/purreow2",
    "mob/irongolem/death", "mob/irongolem/hit1", "mob/irongolem/hit2",
    "mob/irongolem/hit3", "mob/irongolem/hit4", "mob/irongolem/throw",
    "mob/irongolem/walk1", "mob/irongolem/walk2",
    "mob/irongolem/walk3", "mob/irongolem/walk4",
    "mob/zombie/metal1", "mob/zombie/metal2", "mob/zombie/metal3",
    "mob/zombie/wood1", "mob/zombie/wood2", "mob/zombie/wood3",
    "mob/zombie/wood4", "mob/zombie/woodbreak",
}
EXCLUDED_STREAMING = {"where are we now"}

MUSIC_DIRS = ("music", "newmusic")      # -> .pcm
STREAMING_DIR = "streaming"             # -> .pcm (desde .mus descifrado)
EFFECT_DIRS = ("newsound", "sound")     # -> .adp


# --------------------------------------------------------------------------
# Utilidades chicas
# --------------------------------------------------------------------------

def sha1_file(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def sha1_bytes(data):
    return hashlib.sha1(data).hexdigest()


def http_get_bytes(url, timeout=60):
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=timeout) as r:
        return r.read()


def download_verified(url, dest, expected_sha1=None, expected_size=None, refresh=False, log=None):
    """Download `url` to `dest` (via .part, SHA-1 verified). True if downloaded."""
    os.makedirs(os.path.dirname(os.path.abspath(dest)), exist_ok=True)
    if not refresh and os.path.isfile(dest):
        if expected_sha1 is None or sha1_file(dest) == expected_sha1:
            return False
    part = dest + ".part"
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=120) as r, open(part, "wb") as out:
            shutil.copyfileobj(r, out, 1 << 20)
    except (urllib.error.URLError, OSError) as e:
        if os.path.exists(part):
            os.remove(part)
        raise RuntimeError("could not download %s\n%s" % (url, e))
    if expected_size is not None and os.path.getsize(part) != expected_size:
        os.remove(part)
        raise RuntimeError("unexpected size downloading %s" % url)
    if expected_sha1 is not None and sha1_file(part) != expected_sha1:
        os.remove(part)
        raise RuntimeError("SHA-1 mismatch downloading %s (corrupt download)" % url)
    os.replace(part, dest)
    return True


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def download_diff_file(url, dest, expected_size, expected_sha256):
    """Download one diff/ file verifying size and MANIFEST SHA-256."""
    os.makedirs(os.path.dirname(os.path.abspath(dest)), exist_ok=True)
    part = dest + ".part"
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    try:
        with urllib.request.urlopen(req, timeout=120) as r, open(part, "wb") as out:
            shutil.copyfileobj(r, out, 1 << 20)
    except (urllib.error.URLError, OSError) as e:
        if os.path.exists(part):
            os.remove(part)
        raise RuntimeError("could not download the diff from %s\n%s" % (url, e))
    if expected_size is not None and os.path.getsize(part) != expected_size:
        os.remove(part)
        raise RuntimeError("unexpected size downloading %s" % url)
    if expected_sha256 is not None and sha256_file(part) != expected_sha256:
        os.remove(part)
        raise RuntimeError("SHA-256 mismatch downloading %s "
                           "(the repo MANIFEST does not match)" % url)
    os.replace(part, dest)


def java_string_hash(text):
    """String.hashCode() de Java (sobre unidades UTF-16)."""
    h = 0
    for ch in text:
        h = (31 * h + ord(ch)) & 0xFFFFFFFF
    return h


def decrypt_mus(data, filename):
    """
    MusInputStream de Minecraft 1.2.5: cada byte va XOR con el byte alto
    del hash rodante, y el hash se actualiza con el byte ya descifrado:
        hash = hash * 0x1dba038f + 0x14ee3 * (byte con signo)
    `filename` es solo el basename, p. ej. "cat.mus".
    """
    h = java_string_hash(filename)
    out = bytearray(len(data))
    for i, enc in enumerate(data):
        b = enc ^ ((h >> 8) & 0xFF)
        out[i] = b
        sb = b - 256 if b >= 128 else b
        h = (h * 0x001DBA038F + 0x00014EE3 * (sb & 0xFFFFFFFF)) & 0xFFFFFFFF
    return bytes(out)


# --------------------------------------------------------------------------
# Encoder SPU2-ADPCM (.adp / APCM) - reemplazo propio de adpenc
# --------------------------------------------------------------------------
# Formato (el mismo que decodifica Ps2AdpcmStreamDecoder del juego):
#   header 16 bytes: "APCM", version, canales, loop, 0, pitch, muestras
#                    pitch = sampleRate * 4096 / 48000  (22050 -> 1881)
#   bloques de 16 bytes: [predictor<<4|shift, flags, 28 nibbles ...]
#                    2 nibbles por byte, nibble bajo primero, con signo.
# El juego (SoundManager_PS2) reescribe la cola al cargar (bloque final
# en silencio con flags 0x07), igual que con los .adp de adpenc.

_ADP_PREDICTORS = ((0, 0), (60, 0), (115, -52), (98, -55), (122, -60))
_ADP_SAMPLES_PER_BLOCK = 28


def _adp_asr(value, shift):
    """El arithmeticShiftRight del decoder C++ del juego (con redondeo)."""
    if shift <= 0:
        return value
    if value >= 0:
        return value >> shift
    return -(((-value) + ((1 << shift) - 1)) >> shift)


def encode_adp(samples, sample_rate=SAMPLE_RATE, channels=1):
    """
    samples: secuencia de enteros s16 de UN canal (mono).
    Devuelve el .adp completo (header + bloques + bloque terminador).
    Elige predictor y shift por bloque minimizando el error residual
    (SNR medida sobre los efectos de 1.2.5: igual o mejor que adpenc).
    """
    if channels != 1:
        raise ValueError("encode_adp solo implementa mono (los efectos van mono)")
    n = len(samples)
    if n == 0:
        raise ValueError("empty sample: cannot encode an .adp")
    pitch = int(sample_rate * 4096 / 48000)
    out = bytearray(struct.pack("<4sBBBBII", b"APCM", 1, channels, 0, 0, pitch, n))
    blocks = (n + _ADP_SAMPLES_PER_BLOCK - 1) // _ADP_SAMPLES_PER_BLOCK
    h1 = h2 = 0
    for bi in range(blocks):
        blk = list(samples[bi * 28:(bi + 1) * 28])
        if len(blk) < 28:
            blk += [0] * (28 - len(blk))
        # --- elegir predictor: menor energia residual (lazo abierto) ---
        best_err = None
        best_pred = 0
        best_res = None
        for pi, (p1, p2) in enumerate(_ADP_PREDICTORS):
            hh1, hh2 = h1, h2
            err = 0
            res = []
            for x in blk:
                r = x - _adp_asr(hh1 * p1 + hh2 * p2 + 32, 6)
                res.append(r)
                err += r * r
                hh2 = hh1
                hh1 = x
            if best_err is None or err < best_err:
                best_err, best_pred, best_res = err, pi, res
        p1, p2 = _ADP_PREDICTORS[best_pred]
        # --- elegir shift: paso de cuantizacion acorde al mayor residual ---
        maxr = max(abs(r) for r in best_res) if best_res else 0
        q = (maxr + 6) // 7
        step_exp = (q - 1).bit_length() if q > 1 else 0
        step_exp = max(0, min(12, step_exp))
        shift = 12 - step_exp
        step = 1 << (12 - shift)
        half = step // 2
        # --- codificar en lazo cerrado (la historia es lo DECODIFICADO) ---
        nibbles = []
        hh1, hh2 = h1, h2
        for x in blk:
            pred = _adp_asr(hh1 * p1 + hh2 * p2 + 32, 6)
            need = x - pred
            if need >= 0:
                nib = (need + half) // step
            else:
                nib = -(((-need) + half) // step)
            nib = -8 if nib < -8 else (7 if nib > 7 else nib)
            nibbles.append(nib)
            decoded = pred + nib * step
            if decoded > 32767:
                decoded = 32767
            elif decoded < -32768:
                decoded = -32768
            hh2 = hh1
            hh1 = decoded
        h1, h2 = hh1, hh2
        block = bytearray(16)
        block[0] = (best_pred << 4) | shift
        block[1] = 0x01 if bi == blocks - 1 else 0x00
        for i in range(14):
            block[2 + i] = (nibbles[2 * i] & 0x0F) | ((nibbles[2 * i + 1] & 0x0F) << 4)
        out += block
    # Bloque terminador: silencio con End+Repeat+LoopStart, como adpenc.
    out += bytes((0x0C, 0x07)) + b"\x00" * 14
    return bytes(out)


# --------------------------------------------------------------------------
# ffmpeg: decodificar .ogg (y .mus descifrado) a WAV/PCM
# --------------------------------------------------------------------------

def find_ffmpeg(explicit=None):
    if explicit:
        if os.path.isfile(explicit):
            return explicit
        found = shutil.which(explicit)
        if found:
            return found
        raise RuntimeError("ffmpeg not found at: %s\n"
                           "Point to ffmpeg.exe (GUI) or install ffmpeg." % explicit)
    found = shutil.which("ffmpeg")
    if found:
        return found
    try:
        import imageio_ffmpeg  # opcional, si el usuario lo instalo
        return imageio_ffmpeg.get_ffmpeg_exe()
    except Exception:
        return None


def _run_ffmpeg(cmd, what):
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        tail = (r.stderr or "").strip().splitlines()[-5:]
        raise RuntimeError("ffmpeg failed converting %s:\n%s" % (what, "\n".join(tail)))


def decode_ogg_to_samples(ffmpeg, src, tmp_wav):
    """Decodifica un audio a samples s16 mono 22050 (via WAV temporal)."""
    _run_ffmpeg([ffmpeg, "-v", "error", "-nostdin", "-y", "-i", src,
                 "-vn", "-ac", "1", "-ar", str(SAMPLE_RATE),
                 "-c:a", "pcm_s16le", tmp_wav], src)
    with wave.open(tmp_wav, "rb") as w:
        if w.getnchannels() != 1 or w.getsampwidth() != 2 or w.getframerate() != SAMPLE_RATE:
            raise RuntimeError("salida de ffmpeg inesperada para %s "
                               "(%d canales, %d Hz)" % (src, w.getnchannels(), w.getframerate()))
        raw = w.readframes(w.getnframes())
    samples = array.array("h")
    samples.frombytes(raw)
    if sys.byteorder == "big":
        samples.byteswap()
    return samples


def decode_ogg_to_pcm_file(ffmpeg, src, dst):
    """Decodifica un audio a .pcm crudo s16 mono 22050 (formato del juego)."""
    _run_ffmpeg([ffmpeg, "-v", "error", "-nostdin", "-y", "-i", src,
                 "-vn", "-ac", "1", "-ar", str(SAMPLE_RATE),
                 "-c:a", "pcm_s16le", "-f", "s16le", dst], src)


# --------------------------------------------------------------------------
# Empaquetado MCPK (mismo formato que make_pak.py del proyecto)
# --------------------------------------------------------------------------

def _fnv1a32(text):
    v = 0x811C9DC5
    for b in text.encode("utf-8"):
        v ^= b
        v = (v * 0x01000193) & 0xFFFFFFFF
    return v


def _align(value, alignment):
    return (value + alignment - 1) // alignment * alignment


def collect_pak_files(root):
    """(key, path, size) of every regular file under `root`, sorted."""
    entries = []
    seen = {}
    for directory, _, names in os.walk(root):
        for name in names:
            full = os.path.join(directory, name)
            key = os.path.relpath(full, root).replace(os.sep, "/")
            if key.lower().startswith(PAK_EXCLUDED_PREFIXES):
                continue
            lowered = key.lower()
            if lowered in seen:
                raise RuntimeError("colision de mayusculas en el pak: %s y %s "
                                   "serian la misma entrada" % (seen[lowered], key))
            seen[lowered] = key
            entries.append((key, full, os.path.getsize(full)))
    entries.sort(key=lambda e: e[0])
    return entries


def build_pak(root, output, data_align=64):
    """Pack the `root` tree into `output` (MCPK .pak). Returns (entries, bytes)."""
    files = collect_pak_files(root)
    if not files:
        raise RuntimeError("no files to pack in %s" % root)
    names = bytearray()
    records = []
    for key, full, size in files:
        name_offset = len(names)
        names += key.encode("utf-8") + b"\x00"
        records.append([_fnv1a32(key.lower()), name_offset, 0, size, key, full])
    records.sort(key=lambda r: (r[0], r[4]))
    table_offset = PAK_HEADER_BYTES
    names_offset = table_offset + len(records) * PAK_ENTRY_BYTES
    data_offset = _align(names_offset + len(names), data_align)
    cursor = data_offset
    for record in records:
        record[2] = cursor
        cursor = _align(cursor + record[3], data_align)
    os.makedirs(os.path.dirname(os.path.abspath(output)), exist_ok=True)
    with open(output, "wb") as out:
        out.write(struct.pack(">4sIIIIIII", PAK_MAGIC, PAK_VERSION, len(records),
                              table_offset, names_offset, len(names), data_align, 0))
        for hash_value, name_offset, offset, size, _, _ in records:
            out.write(struct.pack(">IIII", hash_value, name_offset, offset, size))
        out.write(bytes(names))
        out.write(b"\x00" * (data_offset - out.tell()))
        for _, _, offset, size, key, full in records:
            out.write(b"\x00" * (offset - out.tell()))
            with open(full, "rb") as src:
                copied = 0
                while True:
                    chunk = src.read(1 << 20)
                    if not chunk:
                        break
                    out.write(chunk)
                    copied += len(chunk)
            if copied != size:
                raise RuntimeError("%s changed size while packing" % key)
        out.write(b"\x00" * (_align(out.tell(), data_align) - out.tell()))
        total = out.tell()
    return len(records), total


# --------------------------------------------------------------------------
# Descarga desde la API de Mojang
# --------------------------------------------------------------------------

class Mojang125(object):
    def __init__(self, cache_dir, log, refresh=False):
        self.cache = cache_dir
        self.log = log
        self.refresh = refresh
        self.objects_dir = os.path.join(cache_dir, "objects")
        os.makedirs(self.objects_dir, exist_ok=True)

    def resolve(self):
        """Devuelve (cliente, indice_recursos) verificados por SHA-1."""
        self.log("Consultando la API de Mojang (version_manifest_v2)...")
        manifest = json.loads(http_get_bytes(VERSION_MANIFEST_URL).decode("utf-8"))
        entry = None
        for v in manifest.get("versions", []):
            if v.get("id") == MC_VERSION:
                entry = v
                break
        if entry is None:
            raise RuntimeError("version %s is not in Mojang's manifest" % MC_VERSION)
        raw = http_get_bytes(entry["url"])
        if sha1_bytes(raw) != entry.get("sha1"):
            raise RuntimeError("SHA-1 of the %s JSON does not match the manifest" % MC_VERSION)
        doc = json.loads(raw.decode("utf-8"))
        client = doc["downloads"]["client"]
        aidx = doc["assetIndex"]
        raw_idx = http_get_bytes(aidx["url"])
        if sha1_bytes(raw_idx) != aidx.get("sha1"):
            raise RuntimeError("SHA-1 of the asset index %s does not match" % aidx.get("id"))
        index = json.loads(raw_idx.decode("utf-8"))
        return client, index

    def client_jar(self, client):
        dest = os.path.join(self.cache, "client-%s.jar" % MC_VERSION)
        if download_verified(client["url"], dest, client.get("sha1"),
                             client.get("size"), self.refresh, self.log):
            self.log("client.jar %s downloaded and verified (SHA-1 ok)" % MC_VERSION)
        else:
            self.log("client.jar %s already cached (SHA-1 ok)" % MC_VERSION)
        return dest

    def object_path(self, hash_):
        return os.path.join(self.objects_dir, hash_[:2], hash_)

    def ensure_objects(self, objects, keys, progress=None):
        """Baja (concurrencia) todos los objetos `keys` del indice a cache/objects."""
        hashes = {}
        for key in keys:
            h = objects[key]["hash"]
            hashes[h] = objects[key].get("size")
        todo = []
        for h, size in hashes.items():
            dest = self.object_path(h)
            if self.refresh or not (os.path.isfile(dest) and sha1_file(dest) == h):
                todo.append((h, size, dest))
        if not todo:
            self.log("resources: all %d objects already cached" % len(hashes))
            return
        self.log("resources: downloading %d of %d objects from Mojang..."
                 % (len(todo), len(hashes)))
        done = [0]
        lock = threading.Lock()

        def job(item):
            h, size, dest = item
            download_verified("%s/%s/%s" % (OBJECTS_BASE_URL, h[:2], h), dest, h, size, True)
            with lock:
                done[0] += 1
                return done[0]

        workers = max(1, min(8, os.cpu_count() or 4))
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            for n in pool.map(job, todo):
                if progress:
                    progress(n, len(todo), "downloading resources")
                if n % 50 == 0 or n == len(todo):
                    self.log("  resources: %d/%d objects" % (n, len(todo)))


def extract_jar_assets(jar_path, dest_assets, log):
    """Extract the client.jar data files into dest_assets (= assets/)."""
    count = 0
    try:
        zf = zipfile.ZipFile(jar_path)
    except (OSError, zipfile.BadZipFile) as e:
        raise RuntimeError("%s no es un jar legible (%s)" % (jar_path, e))
    names = set(zf.namelist())
    missing = [n for n in JAR_REQUIRED if n not in names]
    if missing:
        raise RuntimeError("the jar does not look like the Minecraft %s client "
                           "(missing %s)" % (MC_VERSION, ", ".join(missing)))
    for info in zf.infolist():
        name = info.filename
        if info.is_dir() or name.endswith(".class") or name.startswith(JAR_SKIP_PREFIXES):
            continue
        target = os.path.join(dest_assets, *name.split("/"))
        os.makedirs(os.path.dirname(target), exist_ok=True)
        with zf.open(info) as src, open(target, "wb") as out:
            shutil.copyfileobj(src, out)
        count += 1
    log("client.jar: %d asset files extracted" % count)
    return count


def copy_tree_over(src_root, dst_root, log, what, skip=None):
    count = 0
    skipped = 0
    for directory, _, names in os.walk(src_root):
        for name in names:
            s = os.path.join(directory, name)
            rel = os.path.relpath(s, src_root).replace(os.sep, "/")
            if skip and rel.lower() in skip:
                skipped += 1
                continue
            d = os.path.join(dst_root, rel)
            os.makedirs(os.path.dirname(d), exist_ok=True)
            shutil.copy2(s, d)
            count += 1
    log("%s: %d files" % (what, count))
    return count


def parse_diff_manifest(raw_bytes):
    """MANIFEST.txt de diff/: sha256, bytes, categoria, pak, entrada."""
    entries = []
    for line in raw_bytes.decode("utf-8").splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split(None, 4)
        if len(parts) < 5:
            continue
        sha256, size, category, pak, entry = parts
        try:
            size = int(size)
        except ValueError:
            continue
        entries.append({"sha256": sha256, "size": size, "category": category,
                        "pak": pak, "entry": entry.strip()})
    return entries


def ensure_diff_from_repo(diff_dir, cache_dir, paks, enabled, raw_base, log, progress):
    """
    Devuelve la carpeta diff/ efectiva. Si la diferencia local esta
    completa la usa tal cual; si falta (o esta incompleta) y `enabled`,
    baja solo los archivos que faltan desde el repo publico (GitHub raw),
    verificando SHA-256 contra su MANIFEST.txt. Nunca pisa un archivo
    local existente: una carpeta diff/ propia/modificada se respeta.
    Si `diff_dir` no se puede escribir, baja en cache_dir/diff.
    """
    if not diff_dir:
        diff_dir = os.path.join(cache_dir, "diff")

    def pak_present(base, pak):
        root = os.path.join(base, pak)
        if not os.path.isdir(root):
            return False
        for _dir, _sub, names in os.walk(root):
            if names:
                return True
        return False

    def entry_path(base, e):
        return os.path.join(base, e["pak"], *e["entry"].split("/"))

    # ¿Se conoce (por el MANIFEST local) algun archivo faltante?
    missing_known = False
    local_manifest = os.path.join(diff_dir, "MANIFEST.txt")
    if os.path.isfile(local_manifest):
        try:
            with open(local_manifest, "rb") as f:
                for e in parse_diff_manifest(f.read()):
                    if e["pak"] in paks and not os.path.isfile(entry_path(diff_dir, e)):
                        missing_known = True
                        break
        except OSError:
            pass
    if all(pak_present(diff_dir, p) for p in paks) and not missing_known:
        return diff_dir
    if not enabled:
        return diff_dir

    raw_base = (raw_base or DIFF_REPO_RAW_BASE).rstrip("/")
    log("The OptiCraft diff is incomplete in %s" % diff_dir)
    log("Looking it up in the repo: %s/diff/MANIFEST.txt ..." % raw_base)
    try:
        raw_manifest = http_get_bytes(raw_base + "/diff/MANIFEST.txt", timeout=60)
    except Exception as e:
        raise RuntimeError(
            "No local diff/ was found and the repo MANIFEST.txt could not be downloaded "
            "(%s).\n%s\n"
            "Clone https://github.com/erluza/ocheritage-125-assets or "
            "put the diff/ folder next to the script." % (raw_base, e))
    entries = parse_diff_manifest(raw_manifest)
    wanted = [e for e in entries if e["pak"] in paks]
    if not wanted:
        raise RuntimeError("the repo MANIFEST lists no files for: %s"
                           % ", ".join(paks))

    # Carpeta efectiva escribible (si diff/ esta en una ruta de solo
    # lectura, se usa cache/diff y se copian primero los locales que haya).
    effective = diff_dir
    try:
        os.makedirs(effective, exist_ok=True)
        probe = os.path.join(effective, ".och-write-test")
        with open(probe, "wb") as f:
            f.write(b"")
        os.remove(probe)
    except OSError:
        effective = os.path.join(cache_dir, "diff")
        os.makedirs(effective, exist_ok=True)
        log("WARNING: %s is not writable; the diff will be downloaded into %s"
            % (diff_dir, effective))
        for pak in paks:
            src = os.path.join(diff_dir, pak)
            if os.path.isdir(src):
                copy_tree_over(src, os.path.join(effective, pak), log,
                               "existing local diff (%s)" % pak)

    todo = [e for e in wanted if not os.path.isfile(entry_path(effective, e))]
    if todo:
        log("downloading %d diff/ files from the repo..." % len(todo))
        done = [0]
        lock = threading.Lock()

        def job(e):
            rel = e["pak"] + "/" + e["entry"]
            url = raw_base + "/diff/" + urllib.parse.quote(rel, safe="/")
            download_diff_file(url, entry_path(effective, e), e["size"], e["sha256"])
            with lock:
                done[0] += 1
                return done[0]

        workers = max(1, min(8, os.cpu_count() or 4))
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            for n in pool.map(job, todo):
                if progress:
                    progress(0.02 * (n / float(len(todo))), "downloading diff/ from the repo")
                if n % 50 == 0 or n == len(todo):
                    log("  diff/: %d/%d files" % (n, len(todo)))
    # Guardar el MANIFEST solo si no habia uno local (si habia, se respeta).
    local_mp = os.path.join(effective, "MANIFEST.txt")
    if not os.path.isfile(local_mp):
        with open(local_mp, "wb") as f:
            f.write(raw_manifest)
    present = sum(1 for e in wanted if os.path.isfile(entry_path(effective, e)))
    log("diff ready in %s (%d/%d files)" % (effective, present, len(wanted)))
    return effective


# --------------------------------------------------------------------------
# Construccion
# --------------------------------------------------------------------------

def build_all(out_dir, diff_dir, cache_dir, ffmpeg_explicit, only, log, progress,
              refresh=False, download_diff=True, diff_raw_base=None):
    """
    Construye los .pak pedidos en `only` dentro de `out_dir`.
    log(msg) y progress(fraccion_o_None, msg) son callbacks de GUI/CLI.
    Si download_diff y la diferencia local esta incompleta, se baja lo
    que falta desde el repo (ver ensure_diff_from_repo).
    Devuelve la lista de (pak, entradas, bytes, ruta) construidos.
    """
    results = []
    os.makedirs(out_dir, exist_ok=True)
    os.makedirs(cache_dir, exist_ok=True)
    if not diff_dir:
        diff_dir = os.path.join(cache_dir, "diff")
    # Orden fijo: assets.pak primero (es el obligatorio).
    ordered = [p for p in ("assets.pak", "newfeatures.pak", "proto.pak") if p in only]
    if ordered:
        diff_dir = ensure_diff_from_repo(diff_dir, cache_dir, ordered,
                                         download_diff, diff_raw_base, log, progress)

    ffmpeg = None
    mojang = None
    index = None
    jar_path = None
    if "assets.pak" in ordered:
        ffmpeg = find_ffmpeg(ffmpeg_explicit)
        if not ffmpeg:
            raise RuntimeError(
                "ffmpeg was not found.\n"
                "Install ffmpeg (https://ffmpeg.org/download.html), put it on PATH,\n"
                "or point to it with --ffmpeg / the ffmpeg field in the window.")
        log("ffmpeg: %s" % ffmpeg)
        mojang = Mojang125(cache_dir, log, refresh)
        progress(0.02, "contacting Mojang")
        client, index = mojang.resolve()
        jar_path = mojang.client_jar(client)

    with tempfile.TemporaryDirectory(prefix="och125-") as tmp:
        # ---------------- assets.pak ----------------
        if "assets.pak" in ordered:
            data_root = os.path.join(tmp, "assets-data")
            assets_root = os.path.join(data_root, "assets")
            os.makedirs(assets_root)
            progress(0.06, "extracting client.jar")
            extract_jar_assets(jar_path, assets_root, log)
            objects = index["objects"]

            # --- clasificar objetos del indice pre-1.6 ---
            adp_jobs = []       # (clave_indice, destino_rel) .ogg -> .adp
            pcm_jobs = []       # (clave_indice, destino_rel, es_mus)
            for key in sorted(objects):
                if key.startswith("newsound/") and key.endswith(".ogg"):
                    rel = key[len("newsound/"):]
                    stem = rel[:-4]
                    if stem in EXCLUDED_NEWSOUND:
                        continue
                    adp_jobs.append((key, "resources/newsound/" + stem + ".adp"))
                elif key.startswith("sound/") and key.endswith(".ogg"):
                    rel = key[len("sound/"):]
                    adp_jobs.append((key, "resources/sound/" + rel[:-4] + ".adp"))
                elif key.startswith("music/") and key.endswith(".ogg"):
                    rel = key[len("music/"):]
                    pcm_jobs.append((key, "resources/music/" + rel[:-4] + ".pcm", False))
                elif key.startswith("newmusic/") and key.endswith(".ogg"):
                    rel = key[len("newmusic/"):]
                    pcm_jobs.append((key, "resources/newmusic/" + rel[:-4] + ".pcm", False))
                elif key.startswith("pe/") and key.endswith(".png"):
                    rel = key[len("pe/"):]
                    pcm_jobs.append((key, "resources/pe/" + rel, False))  # copia tal cual
            # streaming: un solo .pcm por tema; se prefiere el .mus
            # (descifrado) y si no hay, el .ogg del mismo tema.
            stems = {}
            for key in sorted(objects):
                if not key.startswith("streaming/"):
                    continue
                fname = key[len("streaming/"):]
                stem, ext = os.path.splitext(fname)
                if stem in EXCLUDED_STREAMING:
                    continue
                if ext == ".mus" or stem not in stems:
                    stems[stem] = (key, ext == ".mus")
            for stem in sorted(stems):
                key, is_mus = stems[stem]
                pcm_jobs.append((key, "resources/streaming/%s.pcm" % stem, is_mus))

            # --- descargar objetos (cache tipo launcher, por hash) ---
            def dl_progress(done, total, _msg):
                progress(0.08 + 0.22 * (done / float(total)) if total else 0.30,
                         "downloading Mojang resources")
            mojang.ensure_objects(objects, [k for k, _ in adp_jobs] +
                                  [k for k, _, _ in pcm_jobs], dl_progress)

            tmp_wav = os.path.join(tmp, "tmp.wav")
            tmp_ogg = os.path.join(tmp, "tmp-from-mus.ogg")
            total_jobs = len(adp_jobs) + len(pcm_jobs)
            done_jobs = 0

            def job_progress():
                progress(0.30 + 0.55 * (done_jobs / float(total_jobs)) if total_jobs else 0.85,
                         "converting sounds")

            # --- efectos: .ogg -> .adp ---
            log("converting effects to .adp (SPU2-ADPCM mono 22050)...")
            for key, rel in adp_jobs:
                src = mojang.object_path(objects[key]["hash"])
                samples = decode_ogg_to_samples(ffmpeg, src, tmp_wav)
                adp = encode_adp(samples)
                dst = os.path.join(data_root, *rel.split("/"))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                with open(dst, "wb") as out:
                    out.write(adp)
                done_jobs += 1
                if done_jobs % 25 == 0 or done_jobs == len(adp_jobs):
                    log("  .adp: %d/%d" % (done_jobs, len(adp_jobs)))
                job_progress()
            # --- musica/discos: .ogg/.mus -> .pcm mono; pe/*.png copia ---
            log("converting music and discs to .pcm mono 22050...")
            for key, rel, is_mus in pcm_jobs:
                src = mojang.object_path(objects[key]["hash"])
                dst = os.path.join(data_root, *rel.split("/"))
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                if rel.endswith(".png"):
                    shutil.copyfile(src, dst)
                else:
                    if is_mus:
                        with open(src, "rb") as f:
                            raw = f.read()
                        with open(tmp_ogg, "wb") as f:
                            f.write(decrypt_mus(raw, os.path.basename(key)))
                        src = tmp_ogg
                    decode_ogg_to_pcm_file(ffmpeg, src, dst)
                done_jobs += 1
                job_progress()
            log("  .pcm: done")

            # --- diferencia OptiCraft (diff/assets.pak/**) ---
            diff_assets = os.path.join(diff_dir, "assets.pak") if diff_dir else None
            if diff_assets and os.path.isdir(diff_assets):
                # OCH 112.0 restored the classic Minecraft 1.2.5 main-menu
                # button art: assets/gui/gui.png always comes from client.jar,
                # never from the diff overlay (which in 105.0 carried the
                # green "bedrock" button style).
                copy_tree_over(diff_assets, data_root, log,
                               "OptiCraft diff (diff/assets.pak)",
                               skip={"assets/gui/gui.png"})
            else:
                log("WARNING: diff/assets.pak was not found; assets.pak "
                    "will contain only Mojang files (no skins/menu/tutorial).")

            # Repo-local asset overrides (tracked with the source): currently the
            # Legacy class panorama migrated from SD-OptiCraft and the Minecraft
            # PlayStation 2 Edition logo used by the Original Logo option.
            override_assets = os.path.join(
                os.path.dirname(os.path.abspath(__file__)),
                "resources", "asset_overrides")
            if os.path.isdir(override_assets):
                copy_tree_over(override_assets, data_root, log,
                               "OptiCraft asset overrides")

            progress(0.88, "packing assets.pak")
            out_path = os.path.join(out_dir, "assets.pak")
            n, size = build_pak(data_root, out_path, PAK_ALIGN["assets.pak"])
            results.append(("assets.pak", n, size, out_path))
            log("assets.pak: %d entries, %.1f MB -> %s" % (n, size / 1048576.0, out_path))
            exp = PAK_EXPECTED_ENTRIES["assets.pak"]
            if n != exp:
                log("WARNING: assets.pak has %d entries and the 112.0 USB "
                    "build has %d (check diff/ and exclusions)." % (n, exp))

        # ---------------- newfeatures.pak / proto.pak ----------------
        for pak in ("newfeatures.pak", "proto.pak"):
            if pak not in ordered:
                continue
            src_root = os.path.join(diff_dir, pak) if diff_dir else None
            if not src_root or not os.path.isdir(src_root):
                raise RuntimeError(
                    "%s is missing to build %s.\n"
                    "That .pak is 100%% OptiCraft diff: clone this full "
                    "repository (script + diff/), point --diff / the Diff "
                    "field at another diff folder, or enable downloading "
                    "diff/ from the repo (--no-download-diff disables it)." % (src_root, pak))
            progress(0.95, "packing " + pak)
            out_path = os.path.join(out_dir, pak)
            n, size = build_pak(src_root, out_path, PAK_ALIGN[pak])
            results.append((pak, n, size, out_path))
            log("%s: %d entries, %.1f MB -> %s" % (pak, n, size / 1048576.0, out_path))
            exp = PAK_EXPECTED_ENTRIES[pak]
            if n != exp:
                log("WARNING: %s has %d entries and the 112.0 USB build "
                    "has %d (check diff/)." % (pak, n, exp))

    progress(1.0, "done")
    return results


# --------------------------------------------------------------------------
# CLI
# --------------------------------------------------------------------------

def cli_main(argv):
    p = argparse.ArgumentParser(
        description="OptiCraft Heritage 1.2.5 builder for assets.pak "
                    "(from the Mojang API + this repo's diff/).")
    p.add_argument("--cli", action="store_true", help="console mode (no window)")
    p.add_argument("--gui", action="store_true", help="open the classic window")
    p.add_argument("--out", default=None,
                   help="output folder for the .paks (default: ./salida next to the script)")
    p.add_argument("--diff", default=None,
                   help="repo diff/ folder (default: ./diff next to the script)")
    p.add_argument("--cache", default=None,
                   help="Mojang download cache (default: ./cache next to the script)")
    p.add_argument("--ffmpeg", default=None, help="path to ffmpeg/ffmpeg.exe")
    p.add_argument("--only", default=None,
                   help="comma-separated list: assets.pak,newfeatures.pak,proto.pak")
    p.add_argument("--refresh", action="store_true",
                   help="download again even if cached")
    p.add_argument("--no-download-diff", action="store_true",
                   help="do not download diff/ from the repo if missing locally "
                        "(by default only what is missing is fetched, SHA-256 verified)")
    p.add_argument("--diff-url", default=None,
                   help="raw base URL of the diff repo "
                        "(default: %s)" % DIFF_REPO_RAW_BASE)
    args = p.parse_args(argv[1:])
    if args.gui:
        return run_gui()
    script_dir = os.path.dirname(os.path.abspath(__file__))
    out_dir = os.path.abspath(args.out) if args.out else os.path.join(script_dir, "salida")
    diff_dir = os.path.abspath(args.diff) if args.diff else os.path.join(script_dir, "diff")
    cache_dir = os.path.abspath(args.cache) if args.cache else os.path.join(script_dir, "cache")
    if args.only:
        only = [s.strip() for s in args.only.split(",") if s.strip()]
        bad = [s for s in only if s not in PAK_ALIGN]
        if bad:
            p.error("unknown pak(s): %s (valid: %s)" % (", ".join(bad), ", ".join(PAK_ALIGN)))
    else:
        only = list(PAK_ALIGN)
    if "assets.pak" not in only:
        print("WARNING: assets.pak is the only required pack and it will not be built.")

    # License gate: a legitimate Mojang copy is required to use the packs.
    # Enter (empty answer) means yes, like the classic [Y/n] prompt.
    while True:
        try:
            answer = input(
                "Do you own a legitimately licensed copy of Minecraft?\n"
                "A legitimate copy is required to continue and to use the "
                "generated .pak files. [Y/n] ").strip().lower()
        except EOFError:
            answer = "n"
        if answer in ("", "y", "yes"):
            break
        if answer in ("n", "no"):
            print("Aborted: a legitimate Minecraft license is required.")
            return 1
        print("Please answer Y or n.")

    def log(msg):
        print(msg, flush=True)

    def progress(frac, _msg):
        if frac is not None:
            bar = int(frac * 40)
            print("\r[%s] %3d%%" % ("#" * bar + "." * (40 - bar), int(frac * 100)), end="", flush=True)

    try:
        results = build_all(out_dir, diff_dir, cache_dir, args.ffmpeg, only,
                            log, progress, refresh=args.refresh,
                            download_diff=not args.no_download_diff,
                            diff_raw_base=args.diff_url)
    except Exception as e:
        import traceback
        print("\nERROR: %s" % e, file=sys.stderr)
        traceback.print_exc()
        return 1
    print("")
    for pak, n, size, path in results:
        print("%s: %d entries, %.1f MB  (%s)" % (pak, n, size / 1048576.0, path))
    return 0


# --------------------------------------------------------------------------
# GUI clasica de Windows (tkinter, estilo clasico: gris, bisel, Tahoma)
# --------------------------------------------------------------------------

def run_gui():
    try:
        import tkinter as tk
        from tkinter import filedialog, messagebox, ttk
    except Exception as e:
        print("Could not load tkinter (%s).\n"
              "Windows: it ships with the official Python installer; "
              "Linux: install python3-tk. Console mode: --cli" % e, file=sys.stderr)
        return 1
    try:
        root = tk.Tk()
    except Exception as e:
        print("Could not open the window (%s).\nTry console mode: --cli" % e,
              file=sys.stderr)
        return 1

    script_dir = os.path.dirname(os.path.abspath(__file__))
    BG = "#ece9d8"       # clasico de Windows (2000/XP clasico)
    PANEL = "#f5f4ec"

    root.title("OptiCraft Heritage 1.2.5 - assets.pak builder")
    root.configure(bg=BG)
    root.resizable(True, True)
    root.minsize(640, 520)
    root.geometry("760x600")

    queue = []
    lock = threading.Lock()
    worker_state = {"running": False}

    def qput(kind, value):
        with lock:
            queue.append((kind, value))

    def log_gui(msg):
        qput("log", msg)

    def progress_gui(frac, _msg):
        qput("progress", frac)

    def pump():
        with lock:
            items = list(queue)
            del queue[:]
        for kind, value in items:
            if kind == "log":
                log_text.configure(state="normal")
                log_text.insert("end", value + "\n")
                log_text.see("end")
                log_text.configure(state="disabled")
            elif kind == "progress" and value is not None:
                bar["value"] = int(value * 100)
                status_var.set("Building... %d%%" % int(value * 100))
            elif kind == "done":
                worker_state["running"] = False
                for w in set_busy_widgets:
                    w.configure(state="normal")
                build_btn.configure(state="normal")
                bar["value"] = 100 if value[0] else 0
                if value[0]:
                    names = "\n".join("%s: %d entries, %.1f MB" % (p, n, s / 1048576.0)
                                      for p, n, s, _ in value[1])
                    status_var.set("Done.")
                    append_log("=== Finished ===")
                    messagebox.showinfo(
                        "OptiCraft Heritage 1.2.5",
                        "Assets rebuilt from Mojang + diff/:\n\n%s\n\nFolder:\n%s"
                        % (names, out_var.get()))
                else:
                    status_var.set("ERROR (see the log).")
                    append_log("=== ERROR ===")
                    messagebox.showerror("OptiCraft Heritage 1.2.5",
                                         "Could not build:\n\n%s" % value[1])
        root.after(120, pump)

    def append_log(text):
        log_text.configure(state="normal")
        log_text.insert("end", text + "\n")
        log_text.see("end")
        log_text.configure(state="disabled")

    # ---- encabezado ----
    header = tk.Frame(root, bg="#3b3b3b", height=54)
    header.pack(fill="x")
    tk.Label(header, bg="#3b3b3b", fg="white",
             text="OptiCraft Heritage 1.2.5 — assets.pak (PS2)",
             font=("Tahoma", 13, "bold")).pack(anchor="w", padx=12, pady=(8, 0))
    tk.Label(header, bg="#3b3b3b", fg="#cfcfcf",
             text="Downloads the official Mojang assets (API), converts them and adds diff/. "
                  "No Mojang file ships in this repository.",
             font=("Tahoma", 9)).pack(anchor="w", padx=12, pady=(0, 8))

    body = tk.Frame(root, bg=BG)
    body.pack(fill="both", expand=True, padx=10, pady=8)

    def panel(text):
        f = tk.LabelFrame(body, text=text, bg=PANEL, fg="black",
                          font=("Tahoma", 9, "bold"), padx=8, pady=6)
        f.pack(fill="x", pady=4)
        return f

    def row(parent, label, var):
        r = tk.Frame(parent, bg=PANEL)
        r.pack(fill="x", pady=2)
        tk.Label(r, text=label, bg=PANEL, font=("Tahoma", 9), width=16,
                 anchor="w").pack(side="left")
        e = tk.Entry(r, textvariable=var, font=("Tahoma", 9))
        e.pack(side="left", fill="x", expand=True, padx=(4, 6))
        return r

    set_busy_widgets = []

    def pick_dir(var):
        d = filedialog.askdirectory(title="Choose folder", initialdir=var.get() or script_dir)
        if d:
            var.set(d)

    def pick_ffmpeg():
        f = filedialog.askopenfilename(title="Choose ffmpeg",
                                       filetypes=[("ffmpeg", "ffmpeg.exe;ffmpeg"), ("Todos", "*.*")])
        if f:
            ffmpeg_var.set(f)

    # ---- carpetas ----
    f1 = panel(" Folders ")
    out_var = tk.StringVar(value=os.path.join(script_dir, "salida"))
    r = row(f1, "Pack output:", out_var)
    b = tk.Button(r, text="Browse...", font=("Tahoma", 9), width=12,
                  command=lambda: pick_dir(out_var))
    b.pack(side="right"); set_busy_widgets.append(b)

    diff_var = tk.StringVar(value=os.path.join(script_dir, "diff"))
    r = row(f1, "Difference (diff):", diff_var)
    b = tk.Button(r, text="Browse...", font=("Tahoma", 9), width=12,
                  command=lambda: pick_dir(diff_var))
    b.pack(side="right"); set_busy_widgets.append(b)

    cache_var = tk.StringVar(value=os.path.join(script_dir, "cache"))
    r = row(f1, "Mojang cache:", cache_var)
    b = tk.Button(r, text="Browse...", font=("Tahoma", 9), width=12,
                  command=lambda: pick_dir(cache_var))
    b.pack(side="right"); set_busy_widgets.append(b)

    # ---- que construir ----
    f2 = panel(" What to build ")
    assets_var = tk.BooleanVar(value=True)
    c = tk.Checkbutton(f2, text="assets.pak  (required — 1.2.5 textures/sounds/music + diff)",
                       variable=assets_var, bg=PANEL, font=("Tahoma", 9), state="disabled")
    c.pack(anchor="w")
    nf_var = tk.BooleanVar(value=True)
    c = tk.Checkbutton(f2, text="newfeatures.pak  (new Heritage blocks/items, 100% diff/)",
                       variable=nf_var, bg=PANEL, font=("Tahoma", 9))
    c.pack(anchor="w"); set_busy_widgets.append(c)
    proto_var = tk.BooleanVar(value=True)
    c = tk.Checkbutton(f2, text="proto.pak  (world formats .ocproto, 100% diff/)",
                       variable=proto_var, bg=PANEL, font=("Tahoma", 9))
    c.pack(anchor="w"); set_busy_widgets.append(c)

    # ---- ffmpeg / opciones ----
    f3 = panel(" ffmpeg and options ")
    ffmpeg_var = tk.StringVar(value=find_ffmpeg() or "")
    r = row(f3, "ffmpeg.exe:", ffmpeg_var)
    b = tk.Button(r, text="Browse...", font=("Tahoma", 9), width=12, command=pick_ffmpeg)
    b.pack(side="right"); set_busy_widgets.append(b)
    tk.Label(f3, bg=PANEL, font=("Tahoma", 8), fg="#555555",
             text="Needed to convert .ogg/.mus. Leave it alone if ffmpeg is on PATH "
                  "(Windows: winget install Gyan.FFmpeg).").pack(anchor="w")
    use_cache_var = tk.BooleanVar(value=True)
    c = tk.Checkbutton(f3, text="Reuse the Mojang download cache (recommended)",
                       variable=use_cache_var, bg=PANEL, font=("Tahoma", 9))
    c.pack(anchor="w"); set_busy_widgets.append(c)
    download_diff_var = tk.BooleanVar(value=True)
    c = tk.Checkbutton(f3, text="If diff/ is missing or incomplete, download it from the GitHub repo "
                                "(erluza/ocheritage-125-assets, SHA-256)",
                       variable=download_diff_var, bg=PANEL, font=("Tahoma", 9))
    c.pack(anchor="w"); set_busy_widgets.append(c)

    # ---- botones ----
    btns = tk.Frame(body, bg=BG)
    btns.pack(fill="x", pady=6)

    def open_out():
        p = out_var.get()
        os.makedirs(p, exist_ok=True)
        if sys.platform.startswith("win"):
            os.startfile(p)  # noqa: S606 - abrir carpeta elegida por el usuario
        elif sys.platform == "darwin":
            subprocess.run(["open", p], check=False)
        else:
            subprocess.run(["xdg-open", p], check=False)

    def start_build():
        if worker_state["running"]:
            return
        if not messagebox.askyesno(
                "OptiCraft Heritage 1.2.5",
                "Do you own a legitimately licensed copy of Minecraft?\n\n"
                "A legitimate copy is required to continue and to use the "
                "generated .pak files."):
            append_log("=== Aborted: a legitimate Minecraft license is required. ===")
            return
        only = ["assets.pak"]
        if nf_var.get():
            only.append("newfeatures.pak")
        if proto_var.get():
            only.append("proto.pak")
        out_dir = out_var.get().strip()
        diff_dir = diff_var.get().strip() or os.path.join(script_dir, "diff")
        cache_dir = cache_var.get().strip() or os.path.join(script_dir, "cache")
        ff = ffmpeg_var.get().strip() or None
        refresh = not use_cache_var.get()
        if not out_dir:
            messagebox.showerror("OptiCraft", "The output folder is missing.")
            return
        worker_state["running"] = True
        build_btn.configure(state="disabled")
        for w in set_busy_widgets:
            w.configure(state="disabled")
        bar["value"] = 0
        status_var.set("Building...")
        append_log("=== Build started: %s ===" % ", ".join(only))
        append_log("Salida: %s" % out_dir)

        def run():
            try:
                res = build_all(out_dir, diff_dir, cache_dir, ff, only,
                                log_gui, progress_gui, refresh=refresh,
                                download_diff=download_diff_var.get())
                qput("done", (True, res))
            except Exception as e:
                qput("done", (False, str(e)))
        threading.Thread(target=run, daemon=True).start()

    build_btn = tk.Button(btns, text="Build the .paks", font=("Tahoma", 10, "bold"),
                          width=22, command=start_build)
    build_btn.pack(side="left", padx=(0, 6))
    tk.Button(btns, text="Open output folder", font=("Tahoma", 9), width=24,
              command=open_out).pack(side="left", padx=6)
    tk.Button(btns, text="Exit", font=("Tahoma", 9), width=10,
              command=root.destroy).pack(side="right")

    # ---- progreso y registro ----
    bar = ttk.Progressbar(body, orient="horizontal", mode="determinate", maximum=100)
    bar.pack(fill="x", pady=(4, 2))
    status_var = tk.StringVar(value="Ready. assets.pak is required; newfeatures/proto "
                                    "come 100% from diff/.")
    tk.Label(body, textvariable=status_var, bg=BG, font=("Tahoma", 9),
             anchor="w").pack(fill="x")
    log_frame = tk.LabelFrame(body, text=" Log ", bg=PANEL, font=("Tahoma", 9, "bold"))
    log_frame.pack(fill="both", expand=True, pady=4)
    log_text = tk.Text(log_frame, font=("Consolas", 9), bg="white", fg="#111111",
                       state="disabled", wrap="word")
    scroll = tk.Scrollbar(log_frame, command=log_text.yview)
    log_text.configure(yscrollcommand=scroll.set)
    scroll.pack(side="right", fill="y")
    log_text.pack(fill="both", expand=True)

    # Centro la ventana en la pantalla (clasico).
    root.update_idletasks()
    w, h = root.winfo_width(), root.winfo_height()
    x = (root.winfo_screenwidth() - w) // 2
    y = (root.winfo_screenheight() - h) // 2
    root.geometry("+%d+%d" % (max(x, 0), max(y, 0)))

    append_log("OptiCraft Heritage 1.2.5 - Constructor de assets.pak")
    append_log("1) downloads client.jar 1.2.5 + pre-1.6 resources from Mojang's API (SHA-1 ok)")
    append_log("2) converts sounds to .adp and music/discs to .pcm (ffmpeg + .mus XOR)")
    append_log("3) adds diff/ (the OptiCraft part) and packs MCPK")
    append_log("If diff/ is not next to the script, downloads it from the GitHub repo "
               "(SHA-256 from the MANIFEST; local files are never overwritten).")
    if ffmpeg_var.get():
        append_log("ffmpeg detected: %s" % ffmpeg_var.get())
    else:
        append_log("WARNING: ffmpeg was not detected; point to it in the ffmpeg field.")

    pump()
    root.mainloop()
    return 0


def main():
    argv = sys.argv
    if len(argv) <= 1 or "--gui" in argv:
        return run_gui()
    return cli_main(argv)


if __name__ == "__main__":
    sys.exit(main())
