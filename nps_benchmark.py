import argparse
import csv
import re
import subprocess
import sys
import time

POSITIONS = [
    {"category": "Eroeffnung", "label": "Startposition", "fen": "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"},
    {"category": "Eroeffnung", "label": "Italienisch (Giuoco Piano)", "fen": "r1bqk2r/pppp1ppp/2n2n2/2b1p3/2B1P3/2P2N2/PP1P1PPP/RNBQK2R w KQkq - 1 5"},
    {"category": "Eroeffnung", "label": "Spanisch (Ruy Lopez)", "fen": "r1bqkb1r/1ppp1ppp/p1n2n2/4p3/B3P3/5N2/PPPP1PPP/RNBQ1RK1 b kq - 3 5"},
    {"category": "Eroeffnung", "label": "Damengambit angenommen", "fen": "rnbqkb1r/ppp2ppp/4pn2/8/2pP4/4PN2/PP3PPP/RNBQKB1R w KQkq - 0 5"},
    {"category": "Eroeffnung", "label": "Sizilianisch Najdorf-Aufbau", "fen": "rnbqkb1r/1p2pppp/p2p1n2/8/3NP3/2N5/PPP2PPP/R1BQKB1R w KQkq - 0 6"},
    {"category": "Ruhiges_Mittelspiel", "label": "Franzoesisch geschlossene Struktur", "fen": "r1b1k2r/pp2nppp/2n1p3/q1ppP3/3P4/P1P2N2/2P1BPPP/R1BQK2R w KQkq - 5 9"},
    {"category": "Ruhiges_Mittelspiel", "label": "Caro-Kann solide Struktur", "fen": "r2qkbnr/pp1n1pp1/2p1p2p/7P/3P4/3Q1NN1/PPP2PP1/R1B1K2R w KQkq - 0 11"},
    {"category": "Ruhiges_Mittelspiel", "label": "Königsindisch geschlossenes Zentrum", "fen": "r1bq1rk1/ppp1npbp/3p1np1/3Pp3/2P1P3/2N2N2/PP2BPPP/R1BQ1RK1 w - - 1 9"},
    {"category": "Ruhiges_Mittelspiel", "label": "Katalanisch ruhig", "fen": "rn1q1rk1/1ppbbppp/p3pn2/8/P1pP4/5NP1/1PQ1PPBP/RNB2RK1 w - - 1 9"},
    {"category": "Ruhiges_Mittelspiel", "label": "Londonsystem", "fen": "r1bq1rk1/pp3ppp/2nbpn2/2pp4/3P4/2PBPNB1/PP3PPP/RN1QK2R w KQ - 1 8"},
    {"category": "Taktisches_Mittelspiel", "label": "Offener Sizilianer scharf", "fen": "r1bq1rk1/pp2ppbp/2n2np1/3p4/3NP3/2N1BP2/PPPQ2PP/2KR1B1R w - - 0 10"},
    {"category": "Taktisches_Mittelspiel", "label": "Königsgambit angenommen", "fen": "rnbqk2r/ppp2p1p/3b1n2/3PN3/2B2ppP/8/PPPP2P1/RNBQK2R w KQkq - 1 8"},
    {"category": "Taktisches_Mittelspiel", "label": "Damengambit offenes Zentrum", "fen": "rnb2rk1/p1p1qpp1/1p2p2p/3n4/3P4/2N1PN2/PP3PPP/R2QKB1R w KQ - 0 10"},
    {"category": "Taktisches_Mittelspiel", "label": "Italienisch scharfe Linie", "fen": "r1bqk2r/ppppnppp/2n5/b7/2BpP3/2P2N2/P4PPP/RNBQ1RK1 w kq - 2 8"},
    {"category": "Taktisches_Mittelspiel", "label": "Wikinger-Gambit-artige offene Stellung", "fen": "r1b1k1nr/pppq1ppp/2np4/2b5/2B1P3/1QN2N2/PP3PPP/R1B1K2R w KQkq - 2 8"},
    {"category": "Endspiel_wenig_Material", "label": "Bauernendspiel symmetrisch", "fen": "8/5k2/4p3/4P3/8/5K2/6P1/8 w - - 0 1"},
    {"category": "Endspiel_wenig_Material", "label": "Turmendspiel Lucena-artig", "fen": "8/1K1k4/8/8/8/8/1p6/1R6 w - - 0 1"},
    {"category": "Endspiel_wenig_Material", "label": "Turmendspiel Philidor-artig", "fen": "8/8/2k5/8/2K5/8/6r1/4R3 w - - 0 1"},
    {"category": "Endspiel_wenig_Material", "label": "Springerendspiel", "fen": "8/4k3/8/2N5/8/3n4/4K3/8 w - - 0 1"},
    {"category": "Endspiel_wenig_Material", "label": "Damenendspiel", "fen": "8/8/4k3/8/8/3QK3/8/6q1 w - - 0 1"},
    {"category": "Komplexe_Vollstellung", "label": "Kiwipete (bekannte Testposition)", "fen": "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1"},
    {"category": "Komplexe_Vollstellung", "label": "Volle Stellung nach Damentausch-Vorbereitung", "fen": "r1bq1rk1/ppp2ppp/2n1bn2/3pp3/3PP3/2N1BN2/PPP2PPP/R1BQ1RK1 w - - 0 1"},
    {"category": "Komplexe_Vollstellung", "label": "Materialungleichgewicht (Turm+Bauer vs zwei Leichtfiguren)", "fen": "r2q1rk1/ppp1bppp/2n2n2/3p4/3P4/2N1BN2/PPP1BPPP/2RQ1RK1 w - - 0 1"},
    {"category": "Komplexe_Vollstellung", "label": "Vollbesetztes Brett, gesperrtes Zentrum", "fen": "r1bqk2r/ppp2ppp/2n1bn2/3pp3/3PP3/2N1BN2/PPP2PPP/R2QKB1R w KQkq - 0 1"},
    {"category": "Komplexe_Vollstellung", "label": "Asymmetrische Fianchetto-Vollstellung", "fen": "r1bq1rk1/pp2bppp/2n1pn2/2pp4/3P1B2/2P1PN2/PP1N1PPP/R2QKB1R w KQ - 0 1"},
]

INFO_RE = re.compile(r"depth\s+(\d+).*?nodes\s+(\d+).*?time\s+(\d+)")


class EngineProcess:
    def __init__(self, exe_path):
        self.proc = subprocess.Popen(
            [exe_path],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            bufsize=1,
        )

    def send(self, cmd):
        self.proc.stdin.write(cmd + "\n")
        self.proc.stdin.flush()

    def readline(self, timeout=None):
        return self.proc.stdout.readline()

    def wait_for(self, prefix, max_seconds=30):
        deadline = time.time() + max_seconds
        while time.time() < deadline:
            line = self.readline()
            if not line:
                continue
            line = line.strip()
            if line.startswith(prefix):
                return line
        raise TimeoutError(f"Keine Antwort mit Praefix '{prefix}' innerhalb {max_seconds}s")

    def collect_go(self, movetime_ms):
        info_lines = []
        self.send(f"go movetime {movetime_ms}")
        deadline = time.time() + movetime_ms / 1000.0 + 15.0
        while time.time() < deadline:
            line = self.readline()
            if not line:
                continue
            line = line.strip()
            if line.startswith("info depth"):
                info_lines.append(line)
            elif line.startswith("bestmove"):
                return info_lines
        raise TimeoutError("Kein 'bestmove' erhalten -- Engine haengt oder ist abgestuerzt")

    def close(self):
        try:
            self.send("quit")
            self.proc.wait(timeout=5)
        except Exception:
            self.proc.kill()


def compute_nps(info_lines):
    """Liefert (depth_erreicht, nodes_gesamt, time_gesamt_ms, nps_plateau).
    nps_plateau wird als Delta zwischen den letzten zwei Tiefen berechnet
    (nicht kumulativ) -- das ist robuster gegen die langsamen ersten Tiefen."""
    parsed = []
    for line in info_lines:
        m = INFO_RE.search(line)
        if m:
            parsed.append((int(m.group(1)), int(m.group(2)), int(m.group(3))))
    if not parsed:
        return None, None, None, None
    depth, nodes, t = parsed[-1]
    if len(parsed) >= 2:
        _, nodes_prev, t_prev = parsed[-2]
        d_nodes = nodes - nodes_prev
        d_time = t - t_prev
        nps_plateau = round((d_nodes / d_time) * 1000) if d_time > 0 else None
    else:
        nps_plateau = round((nodes / t) * 1000) if t > 0 else None
    return depth, nodes, t, nps_plateau


def main():
    ap = argparse.ArgumentParser(description="NPS-Benchmark ueber 25 kategorisierte Stellungen")
    ap.add_argument("--engine", required=True, help="Pfad zur Chess_Engine.exe")
    ap.add_argument("--movetime", type=int, default=3000, help="Bedenkzeit pro Stellung in ms (Default 3000)")
    ap.add_argument("--out", default="nps_results.csv", help="Ausgabedatei (CSV)")
    args = ap.parse_args()

    print(f"Starte Engine: {args.engine}")
    engine = EngineProcess(args.engine)
    engine.send("uci")
    engine.wait_for("uciok")
    engine.send("isready")
    engine.wait_for("readyok")

    rows = []
    for i, pos in enumerate(POSITIONS, 1):
        print(f"[{i:2d}/25] {pos['category']:26s} | {pos['label']}")
        engine.send(f"position fen {pos['fen']}")
        try:
            info_lines = engine.collect_go(args.movetime)
        except TimeoutError as e:
            print(f"   FEHLER: {e}")
            rows.append({
                "category": pos["category"], "label": pos["label"], "fen": pos["fen"],
                "depth": "", "nodes": "", "time_ms": "", "nps": "",
            })
            continue
        depth, nodes, t, nps = compute_nps(info_lines)
        print(f"   depth={depth} nodes={nodes} time={t}ms nps={nps}")
        rows.append({
            "category": pos["category"], "label": pos["label"], "fen": pos["fen"],
            "depth": depth, "nodes": nodes, "time_ms": t, "nps": nps,
        })

    engine.close()

    with open(args.out, "w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=["category", "label", "fen", "depth", "nodes", "time_ms", "nps"])
        writer.writeheader()
        writer.writerows(rows)

    print(f"\nFertig. Ergebnisse in: {args.out}")
    print("Diese CSV-Datei kannst du direkt in das Viewer-Artefakt einfuegen.")


if __name__ == "__main__":
    main()
