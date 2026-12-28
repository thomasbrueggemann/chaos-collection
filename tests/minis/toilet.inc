// A person who runs round while the tune plays, needs `lag` seconds to notice that it stopped and goes for the nearest free toilet. fool: falls for every hiccup.
static PadFrame looHands(const Game& g, int i, float lag, bool fool = false) {
  const MiniToiletState& s = g.mini.toilet; const MiniRunner& r = g.mini.r[i]; PadFrame f; if (g.mini.ph != MiniPh::Play || r.out || s.seat[i] >= 0) return f;
  V3 to = v3(); float bd = 1e9f; bool go = fool && s.fakeT > 0;
  if (s.ph == LooPh::Dash && s.t > lag) { for (int k = 0; k < s.n; k++) if (s.by[k] < 0 && distXZ(r.p, s.p[k]) < bd) { bd = distXZ(r.p, s.p[k]); to = s.p[k]; go = true; } }
  if (!go) { const float a = std::atan2(r.p.x, r.p.z) + s.dir * 0.35f; to = v3(std::sin(a) * 6.5f, 0, std::cos(a) * 6.5f); }
  const V3 d = normXZ(to - r.p); f.sx = -d.x; f.sy = d.z; return f;
}
static void testMiniToilet() {
  PadFrame none; int won = 0, idle = 0, wet = 0;
  for (int n = 0; n < 12; n++) {
    Game g = miniGame(300 + n, 1, Ctl::Human); miniStart(g, MiniKind::Toilet); bool ok = true, seats = true, soaked = false;
    for (int i = 0; i < 60 * 90 && g.mini.ph != MiniPh::Result; i++) {
      g.setInput(0, looHands(g, 0, 0.35f, n % 3 == 0)); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear();
      const MiniToiletState& s = g.mini.toilet; soaked |= s.wet[0] > 0; int in = 0; for (const MiniRunner& r : g.mini.r) { in += !r.out; if (r.fall <= 0) ok &= lenXZ(r.p) < MINI_R + 0.6f; ok &= finite3(r.p); }
      if (g.mini.ph == MiniPh::Play && s.ph == LooPh::Music) { seats &= s.n == std::min(3, in - 1); if (s.t > 2.f) for (const MiniRunner& r : g.mini.r) ok &= r.out || r.fall > 0 || lenXZ(r.p) > 4.2f; }      // one too few, and the fountains keep everybody out
    }
    CHECK(ok); CHECK(seats); CHECK(g.mini.ph == MiniPh::Result); won += g.mini.r[0].place == 1; idle += g.mini.r[1].place >= 3; wet += soaked;
  }
  CHECK(won >= 2); CHECK(idle == 12); CHECK(wet >= 1);
}
