static void testMiniPump() {
  // whoever hammers wins against somebody who dozes, and nobody walks away from the pump
  Game g = miniGame(9, 1, Ctl::Human); miniStart(g, MiniKind::Pump); const V3 p0 = g.mini.r[0].p; PadFrame none, f;
  for (int i = 0; i < 60 * 40 && g.mini.ph != MiniPh::Result; i++) { f.a = i % 6 < 3; f.sx = 1.f; g.setInput(0, g.mini.ph == MiniPh::Play ? f : none); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear(); }
  CHECK(g.mini.r[0].place == 1); CHECK(g.mini.r[1].place == 4); CHECK(distXZ(p0, g.mini.r[0].p) < 0.01f); CHECK(g.mini.T > 4.f && g.mini.T < 12.f);
}
