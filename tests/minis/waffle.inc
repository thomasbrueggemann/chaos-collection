static void testMiniWaffle() {
  // whoever dozes gets one free bounce and then falls, whoever hops from fresh tile to fresh tile is there much longer; nothing is left standing in the end
  Game g = miniGame(21, 1, Ctl::Human); miniStart(g, MiniKind::Waffle); MiniWaffleState& s = g.mini.waffle; PadFrame none; float out[2] = {0, 0}; int least = WAFFLES, best = -1;
  CHECK(s.left > 60); for (float x = -8.8f; x <= 8.8f; x += 0.4f) for (float z = -8.8f; z <= 8.8f; z += 0.4f) if (std::hypot(x, z) < 8.2f) { const int k = waffleOf(v3(x, 0, z)); CHECK(k >= 0 && s.tile[k].solid()); }      // no holes to begin with
  for (int i = 0; i < 60 * 60 && g.mini.ph != MiniPh::Result; i++) {
    const MiniRunner& r = g.mini.r[1]; PadFrame f; float bd = 1e9f; const int here = waffleOf(r.p);
    if (i % 24 == 0 || best < 0 || !s.tile[best].solid()) for (int k = 0; k < WAFFLES; k++) if (k != here && s.tile[k].solid() && s.tile[k].hp > 0) { const float d = std::fabs(distXZ(waffleAt(k), r.p) - 2.4f) + (s.tile[k].hp == 2 ? 0.f : 1.5f) + lenXZ(waffleAt(k)) * 0.1f; if (d < bd) { bd = d; best = k; } }
    if (best >= 0 && distXZ(waffleAt(best), r.p) > 0.2f) { const V3 d = normXZ(waffleAt(best) - r.p); f.sx = -d.x; f.sy = d.z; const int k = waffleOf(r.p + d * 0.5f); f.a = (k < 0 || !s.tile[k].solid()) && i % 4 < 2; }
    g.setInput(0, none); g.setInput(1, g.mini.ph == MiniPh::Play ? f : none); g.step(tune::SIM_DT); g.events.clear(); least = std::min(least, s.left);
    for (int j = 0; j < 2; j++) if (g.mini.r[j].out && out[j] == 0) out[j] = g.mini.T;
  }
  CHECK(out[0] > 3.f && out[0] < 9.f); CHECK(s.saved[0] == 1); CHECK(g.mini.r[0].place == 4); CHECK(out[1] == 0 || out[1] > out[0] + 3.f); CHECK(least < 45); CHECK(g.mini.T < 39.f);
}
