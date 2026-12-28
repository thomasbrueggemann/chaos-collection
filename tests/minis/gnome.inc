// A person who runs for the jar and lets go `lag` seconds after the gnome has twitched. A lag of 9: never stops.
static PadFrame gnomeHands(const Game& g, int i, float lag) {
  const MiniGnomeState& s = g.mini.gnome; const MiniRunner& r = g.mini.r[i]; PadFrame f; if (g.mini.ph != MiniPh::Play) return f;
  if (lag < 5.f && (s.ph == GnomePh::Look || (s.ph == GnomePh::Warn && s.t > lag) || (s.ph == GnomePh::Hum && s.t < lag * 0.7f))) return f;
  const V3 d = normXZ(v3(0, 0, GNOME_JAR) - r.p); f.sx = -d.x; f.sy = d.z; return f;
}
static void testMiniGnome() {
  PadFrame none; int won = 0, wild = 0, caughtCareful = 0, caughtWild = 0;
  for (int n = 0; n < 12; n++) {      // one who stops in time, one who sleeps
    Game g = miniGame(500 + n, 1, Ctl::Human); miniStart(g, MiniKind::Gnome); bool ok = true, was = false;
    for (int i = 0; i < 60 * 90 && g.mini.ph != MiniPh::Result; i++) { g.setInput(0, gnomeHands(g, 0, 0.35f)); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear(); const MiniGnomeState& s = g.mini.gnome; const bool f = s.fly[0] > 0 && !s.won[0]; caughtCareful += f && !was; was = f; for (const MiniRunner& r : g.mini.r) ok &= lenXZ(r.p) < MINI_R + 0.6f && finite3(r.p); }
    CHECK(ok); CHECK(g.mini.r[1].place == 4); CHECK(g.mini.gnome.cookies[1] == 0); won += g.mini.r[0].place == 1;
  }
  for (int n = 0; n < 12; n++) {      // one who never stops
    Game g = miniGame(500 + n, 1, Ctl::Human); miniStart(g, MiniKind::Gnome); bool was = false;
    for (int i = 0; i < 60 * 90 && g.mini.ph != MiniPh::Result; i++) { g.setInput(0, gnomeHands(g, 0, 9.f)); g.setInput(1, gnomeHands(g, 1, 0.35f)); g.step(tune::SIM_DT); g.events.clear(); const MiniGnomeState& s = g.mini.gnome; const bool f = s.fly[0] > 0 && !s.won[0]; caughtWild += f && !was; was = f; }
    wild += g.mini.r[0].place == 1;
  }
  CHECK(won >= 3); CHECK(caughtCareful == 0); CHECK(caughtWild >= 20); CHECK(wild < won);
}
