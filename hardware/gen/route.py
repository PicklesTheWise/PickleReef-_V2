"""Autoroute a PickleReef board with Freerouting.

    "C:/Program Files/KiCad/10.0/bin/python.exe" hardware/gen/route.py <board-name> <freerouting.jar> [passes]

Fabbed boards (JLC): the control board (4 layers, GND plane and pours) and the mains board (2 layers, no pours:
both layers are real copper, vias are fine).

Single-sided milled boards (none at present): B.Cu is the milled copper. F.Cu is allowed but made expensive, so the
router only uses it when the bottom is blocked: every F.Cu track run is an insulated WIRE LINK fitted
on the component side, with its two ends in the via holes (hardware/out/<board>-links.csv).

Double-sided boards (controller): both sides are milled copper (flip registration on dowel pins).
Vias are hand-made: a 0.6 mm tinned wire through the 1.0 mm hole, soldered both sides. Top-side
tracks may only meet pads that can be soldered from the top (axial parts, disc caps, LEDs, TO-92 /
TO-220 legs, soldered-in DIP ICs); every other pad (sockets, headers, terminals, electrolytics, modules) gets an F.Cu
keepout so the router reaches it from the bottom.

Steps: export Specctra DSN -> embed autoroute costs -> Freerouting headless -> import .ses -> save.
A copy of the unrouted board is kept as <board>.unrouted.kicad_pcb.
"""
import csv
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

import pcbnew

HW = Path(__file__).resolve().parent.parent
KICAD_DIR = HW / "kicad"
DOUBLE_SIDED = set()  # all three boards are single-sided (F.Cu runs are wire links)
# SELV boards with a ground pour on B.Cu: the router never sees GND; the pour picks up every GND pad.
# (Isolation milling leaves the copper anyway, so the pour also saves milling time.)
GND_POUR = set()   # milled 2-layer boards that get GND pours (none at present)
JLC = {"picklereef-control"}  # fabbed by JLCPCB: 4 layers (In1 = GND plane), vias, GND pours on the rest
FAB2 = {"picklereef-mains"}    # fabbed 2-layer, no pours (240 V: nothing floating, nothing poured near the mains)


def drop_net(text, net):
    """Remove a net from the DSN network (and its class lists) so Freerouting leaves it alone."""
    text = re.sub(r'\n\s*\(net "?' + re.escape(net) + r'"?\n\s*\(pins[^)]*\)\n\s*\)', "", text)
    return re.sub(r'(\(class [^\n]*?) "?' + re.escape(net) + r'"?(?=[ )\n])', r"\1", text)


def add_gnd_plane(board):
    """4-layer JLC board: In1.Cu is a solid GND plane. It is in the DSN as a plane, so the router drops a via
    from each GND pad into it instead of routing GND tracks."""
    box = board.GetBoardEdgesBoundingBox()
    z = pcbnew.ZONE(board)
    z.SetLayer(pcbnew.In1_Cu)
    z.SetNet(board.FindNet("GND"))
    z.SetZoneName("GND_PLANE")
    o = z.Outline()
    o.NewOutline()
    for x, y in ((box.GetLeft(), box.GetTop()), (box.GetRight(), box.GetTop()),
                 (box.GetRight(), box.GetBottom()), (box.GetLeft(), box.GetBottom())):
        o.Append(x, y)
    z.SetLocalClearance(pcbnew.FromMM(0.25))
    z.SetMinThickness(pcbnew.FromMM(0.25))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    board.Add(z)


def add_jlc_pours(board):
    """GND copper on the routing layers (GND is routed or via'd first, so the pours only fill the space)."""
    box = board.GetBoardEdgesBoundingBox()
    layers = [(pcbnew.B_Cu, "GND_POUR"), (pcbnew.F_Cu, "GND_POUR_TOP")]
    if board.GetCopperLayerCount() == 4:
        layers.append((pcbnew.In2_Cu, "GND_POUR_IN2"))
    for layer, name in layers:
        z = pcbnew.ZONE(board)
        z.SetLayer(layer)
        z.SetNet(board.FindNet("GND"))
        z.SetZoneName(name)
        o = z.Outline()
        o.NewOutline()
        for x, y in ((box.GetLeft(), box.GetTop()), (box.GetRight(), box.GetTop()),
                     (box.GetRight(), box.GetBottom()), (box.GetLeft(), box.GetBottom())):
            o.Append(x, y)
        z.SetLocalClearance(pcbnew.FromMM(0.3))
        z.SetMinThickness(pcbnew.FromMM(0.25))
        z.SetThermalReliefGap(pcbnew.FromMM(0.3))
        z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.5))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THT_THERMAL)  # SMD pads solid, THT pins thermal
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        board.Add(z)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())


def add_gnd_pour(board):
    """Fill B.Cu with GND, inside the board outline, with milling-friendly clearances and thermal spokes."""
    box = board.GetBoardEdgesBoundingBox()
    z = pcbnew.ZONE(board)
    z.SetLayer(pcbnew.B_Cu)
    z.SetNet(board.FindNet("GND"))
    z.SetZoneName("GND_POUR")
    o = z.Outline()
    o.NewOutline()
    for x, y in ((box.GetLeft(), box.GetTop()), (box.GetRight(), box.GetTop()),
                 (box.GetRight(), box.GetBottom()), (box.GetLeft(), box.GetBottom())):
        o.Append(x, y)
    z.SetLocalClearance(pcbnew.FromMM(0.6))      # a 0.4 mm isolation cut plus margin
    z.SetMinThickness(pcbnew.FromMM(0.6))        # no slivers the bit cannot leave
    z.SetThermalReliefGap(pcbnew.FromMM(0.6))
    z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.8))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    board.Add(z)
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
# footprints whose pads can be soldered from the component side (image names in the DSN)
TOP_SOLDERABLE = ("R_Axial", "C_Disc", "D_DO-", "LED_D", "TO-92", "TO-220")
# soldered-in DIP ICs (not sockets): legs are reachable from the top
TOP_SOLDERABLE_RE = r"^DIP-\d+_W7\.62mm$"


def costs(name):
    """(F.Cu trace cost, via cost). Single-sided: F.Cu is a wire link, keep it rare.
    Double-sided: F.Cu is real copper; a via is a hand-soldered rivet, so still discourage it."""
    if name in JLC or name in FAB2:
        return 1.0, int(os.environ.get("PICKLE_VIA_COST", 30))
    return (1.0, 400) if name in DOUBLE_SIDED else (float(os.environ.get("PICKLE_TOP_COST", 30)), 250)


def top_pad_keepouts(text):
    """Add an F.Cu keepout over every pad of footprints that cannot be soldered from the top."""
    out, pos = [], 0
    for m in re.finditer(r'^    \(image "?([^"\n]+?)"?\n(.*?)^    \)\n', text, re.S | re.M):
        name, body = m.group(1), m.group(2)
        if name.startswith(TOP_SOLDERABLE) or name.startswith("MountingHole") or re.match(TOP_SOLDERABLE_RE, name):
            continue
        keep = []
        for pm in re.finditer(r'^      \(pin (\S+) (?:\(rotate [-\d.]+\) )?\S+ ([-\d.]+) ([-\d.]+)\)', body, re.M):
            size = re.search(r"Pad_(\d+)", pm.group(1))
            d = int(size.group(1)) + 200 if size else 2200
            keep.append(f'      (keepout "" (circle F.Cu {d} {pm.group(2)} {pm.group(3)}))\n')
        end = m.end() - len("    )\n")
        out.append(text[pos:end] + "".join(keep))
        pos = end
    return "".join(out) + text[pos:]


def autoroute_settings(name, layers=2):
    TOP_COST, VIA_COST = costs(name)
    inner = ("      (layer_rule In1.Cu (active off) (preferred_direction horizontal)"
             " (preferred_direction_trace_costs 1.0) (against_preferred_direction_trace_costs 1.2))\n"
             "      (layer_rule In2.Cu (active on) (preferred_direction horizontal)"
             " (preferred_direction_trace_costs 1.2) (against_preferred_direction_trace_costs 1.5))\n") if layers == 4 else ""
    return ("    (autoroute_settings\n"
            "      (fanout off) (autoroute on) (postroute on) (vias on)\n"
            f"      (via_costs {VIA_COST}) (plane_via_costs 5) (start_ripup_costs 100) (start_pass_no 1)\n"
            f"      (layer_rule F.Cu (active on) (preferred_direction horizontal)"
            f" (preferred_direction_trace_costs {TOP_COST}) (against_preferred_direction_trace_costs {TOP_COST}))\n"
            "      (layer_rule B.Cu (active on) (preferred_direction vertical)"
            " (preferred_direction_trace_costs 1.0) (against_preferred_direction_trace_costs 1.2))\n"
            + inner + "    )\n")


def write_links(board, name):
    """Group F.Cu track segments into connected runs; each run is one wire link."""
    segs = [t for t in board.GetTracks() if t.GetLayer() == pcbnew.F_Cu and t.GetClass() == "PCB_TRACK"]
    key = lambda p: (round(pcbnew.ToMM(p.x), 3), round(pcbnew.ToMM(p.y), 3))
    parent = {}

    def find(a):
        while parent.setdefault(a, a) != a:
            parent[a] = parent[parent[a]]
            a = parent[a]
        return a

    for t in segs:
        parent[find(key(t.GetStart()))] = find(key(t.GetEnd()))
    runs = {}
    for t in segs:
        r = runs.setdefault(find(key(t.GetStart())), {"net": t.GetNetname(), "len": 0.0, "deg": {}})
        r["len"] += pcbnew.ToMM(t.GetLength())
        for p in (key(t.GetStart()), key(t.GetEnd())):
            r["deg"][p] = r["deg"].get(p, 0) + 1
    out = HW / "out" / f"{name}-links.csv"
    out.parent.mkdir(exist_ok=True)
    ox, oy = 20.0, 20.0  # board origin used by build.py
    with out.open("w", newline="") as fh:
        w = csv.writer(fh)
        w.writerow(["link", "net", "end_a_x_mm", "end_a_y_mm", "end_b_x_mm", "end_b_y_mm", "routed_length_mm"])
        for i, r in enumerate(runs.values(), 1):
            ends = [p for p, d in r["deg"].items() if d == 1] or list(r["deg"])[:2]
            a, b = ends[0], ends[-1]
            w.writerow([f"W{i}", r["net"], round(a[0] - ox, 2), round(a[1] - oy, 2), round(b[0] - ox, 2),
                        round(b[1] - oy, 2), round(r["len"], 1)])
    return len(runs), out


def prune_gnd_links(board):
    """After the pour is filled, delete each GND wire link (an F.Cu run plus its end vias) that the pour has made
    redundant: remove it, refill, and keep it removed only if nothing becomes unconnected."""
    filler = pcbnew.ZONE_FILLER(board)
    conn = lambda: (filler.Fill(board.Zones()), board.BuildConnectivity(),
                    board.GetConnectivity().GetUnconnectedCount(False))[-1]
    key = lambda p: (p.x, p.y)
    base = conn()
    segs = [t for t in board.GetTracks() if t.GetLayer() == pcbnew.F_Cu and t.GetClass() == "PCB_TRACK"
            and t.GetNetname() == "GND"]
    parent = {}

    def find(a):
        while parent.setdefault(a, a) != a:
            a = parent[a]
        return a

    for t in segs:
        parent[find(key(t.GetStart()))] = find(key(t.GetEnd()))
    runs = {}
    for t in segs:
        runs.setdefault(find(key(t.GetStart())), []).append(t)
    vias = [(key(v.GetPosition()), v) for v in board.GetTracks() if v.GetClass() == "PCB_VIA" and v.GetNetname() == "GND"]
    removed = 0
    gnd = board.FindNet("GND")
    nonet = board.FindNet("")  # net 0: copper that belongs to nothing, so it joins nothing
    for run in runs.values():
        pts = {key(p) for t in run for p in (t.GetStart(), t.GetEnd())}
        items, seen = [], set()
        for it in run + [v for pos, v in vias if pos in pts]:
            if it.m_Uuid.AsString() not in seen:
                seen.add(it.m_Uuid.AsString())
                items.append(it)
        for it in items:
            it.SetNet(nonet)
        if conn() > base:
            for it in items:
                it.SetNet(gnd)
        else:
            for it in items:
                board.Delete(it)
            vias = [(pos, v) for pos, v in vias if pos not in pts]
            removed += 1
    conn()
    print(f"GND links pruned: {removed} of {len(runs)}", flush=True)


def main():
    name, jar = sys.argv[1], sys.argv[2]
    passes = sys.argv[3] if len(sys.argv) > 3 else "100"
    proj = KICAD_DIR / name
    pcb = proj / f"{name}.kicad_pcb"
    work = proj / "autoroute"
    work.mkdir(exist_ok=True)
    shutil.copy(pcb, proj / f"{name}.unrouted.kicad_pcb")

    board = pcbnew.LoadBoard(str(pcb))
    # routing always adds the GND pours (JLC) or many vias; pre-laid copper from build.py is locked
    if sum(t.GetClass() == "PCB_VIA" and not t.IsLocked() for t in board.GetTracks()) > 4 or any(
            z.GetZoneName().startswith("GND_POUR") for z in board.Zones()):
        raise SystemExit(f"{pcb.name} is already routed: rebuild it with build.py first")
    layers = board.GetCopperLayerCount()
    if name in JLC and layers == 4:
        add_gnd_plane(board)
    # MAINS_MARGIN_NOFILL only stops the GND pours; Specctra has no such thing, so hide it from the router
    for z in [z for z in board.Zones() if z.GetZoneName() == "MAINS_MARGIN_NOFILL"]:
        board.Remove(z)
    # The drives' VM copper zones (build.py copper_zones) are plain copper to Freerouting, which will run another
    # net's track straight through one and cut it in two (a 1-Wire track once cut the chip's VM pins off the bulk
    # caps). Cover each with a no-tracks rule area for the router only: it is never saved, because the routed
    # board is loaded fresh from disk before the session is imported. The pre-laid VM / phase stubs are fixed wires.
    for z in [z for z in board.Zones() if z.GetZoneName().startswith("VM_") and not z.GetIsRuleArea()]:
        ka = pcbnew.ZONE(board)
        ka.SetIsRuleArea(True)
        ka.SetDoNotAllowTracks(True)
        ka.SetDoNotAllowVias(False)
        ka.SetDoNotAllowPads(False)
        ka.SetDoNotAllowFootprints(False)
        ka.SetDoNotAllowZoneFills(False)
        ka.SetLayerSet(z.GetLayerSet())
        ka.SetZoneName(z.GetZoneName() + "_NOTRACKS")
        # 0.5 mm inside the zone edge, so pads that just reach into the zone (the charge-pump caps) stay
        # reachable; the strip left is too thin for a track to cross the zone and cut it
        poly = pcbnew.SHAPE_POLY_SET(z.Outline())
        poly.Deflate(pcbnew.FromMM(0.5), pcbnew.CORNER_STRATEGY_CHAMFER_ALL_CORNERS, pcbnew.FromMM(0.01))
        dst = ka.Outline()
        dst.NewOutline()
        for k in range(poly.Outline(0).PointCount()):
            q = poly.Outline(0).CPoint(k)
            dst.Append(q.x, q.y)
        board.Add(ka)
    dsn = work / f"{name}.dsn"
    if not pcbnew.ExportSpecctraDSN(board, str(dsn)):
        raise SystemExit("DSN export failed")
    text = dsn.read_text()
    # KiCad exports every rule area as a keepout. SLOT_MARGIN is only a DRC rule area (it forbids nothing),
    # so drop structure-level keepouts on F.Cu/B.Cu; the slot itself is the "signal" keepout and stays.
    s0 = text.index("  (structure")
    s1 = text.index("    (via ", s0)
    struct = text[s0:s1] if name in JLC else re.sub(r'    \(keepout "" \(polygon [FB]\.Cu [^)]*\)\)\n', "", text[s0:s1])
    text = text[:s0] + struct + text[s1:]
    # insert after the layer/boundary definitions (just before the via definition)
    i = text.index("    (via ", text.index("  (structure"))
    text = text[:i] + autoroute_settings(name, layers) + text[i:]
    if layers == 4:  # In1 is the GND plane: no tracks on it, only plane vias
        text = re.sub(r"(\(layer In1\.Cu\s*\(type )signal", r"\1power", text)
    # GND is routed as a normal net (so every ground pad is joined by copper) and the pour then fills the
    # space round it. Set PICKLE_POUR_ONLY=1 to leave GND to the pour alone (fewer links, but islands).
    if name in GND_POUR and os.environ.get("PICKLE_POUR_ONLY") == "1":
        text = drop_net(text, "GND")
    if name in DOUBLE_SIDED:
        text = top_pad_keepouts(text)
    dsn.write_text(text)

    ses = work / f"{name}.ses"
    cmd = ["java", "-jar", jar, "-de", str(dsn), "-do", str(ses),
           f"--router.autorouter.max_passes={passes}", "--gui.enabled=false",
           # never thin tracks below the netclass width on the milled boards (mains must stay 4 mm); the JLC board
           # needs neck-down so 1.2 mm power tracks can reach fine-pitch pins (HTSSOP, MSOP, USB-C)
           f"--router.automatic_neckdown={'true' if name in JLC else 'false'}",
           # the optimizer stage got killed before writing the session; the JLC board skips it
           *(["--router.optimizer.enabled=false"] if name in JLC else []),
           "--router.hole_to_hole_um=500" if name in JLC or name in FAB2 else "--router.hole_to_hole_um=800",
           "--router.autorouter.fallback_strategies=direct-first,fanout-retry,short-escape,open-escape,no-fanout",
           f"--router.copper_to_edge_clearance_um={3000 if 'mains' in name else (400 if name in JLC else 1000)}"]
    print(" ".join(cmd), flush=True)
    subprocess.run(cmd, check=True)

    board = pcbnew.LoadBoard(str(pcb))
    if not pcbnew.ImportSpecctraSES(board, str(ses)):
        raise SystemExit("SES import failed")
    if name in JLC:
        if layers == 4 and not any(z.GetZoneName() == "GND_PLANE" for z in board.Zones()):
            add_gnd_plane(board)
        add_jlc_pours(board)
    elif name in GND_POUR:
        add_gnd_pour(board)
        prune_gnd_links(board)
    pcbnew.SaveBoard(str(pcb), board)
    if name in JLC or name in FAB2 or name in DOUBLE_SIDED:
        vias = sum(t.GetClass() == "PCB_VIA" for t in board.GetTracks())
        print(f"routed board saved: {pcb}\nvias (hand rivets): {vias}", flush=True)
    else:
        n, out = write_links(board, name)
        print(f"routed board saved: {pcb}\nwire links: {n} -> {out}", flush=True)


if __name__ == "__main__":
    main()
