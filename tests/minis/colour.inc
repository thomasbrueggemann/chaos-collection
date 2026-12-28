static void testMiniColour() {
  // somebody who reads the sign gets to the end, somebody who dozes is out; the first round is free for both; the sign always leaves a place to stand
  int reader = 0, dozer = 0, twists = 0;
  for (int n = 0; n < 8; n++) {
    Game g = miniGame(60 + n, 1, Ctl::Human); miniStart(g, MiniKind::Colour); MiniColourState& s = g.mini.colour; PadFrame none; ColourPh was = s.ph;
    while (g.mini.on() && g.mini.ph != MiniPh::Result) {
      const MiniRunner& r = g.mini.r[0]; PadFrame f;
      if (s.ph != ColourPh::Mix) { int best = -1; float bd = 1e9f; for (int k = 0; k < FIELDS; k++) if (s.safe(k)) if (const float d = distXZ(fieldAt(k), r.p); d < bd) { bd = d; best = k; } if (best >= 0 && bd > 0.3f) { const V3 d = normXZ(fieldAt(best) - r.p); f.sx = -d.x; f.sy = d.z; f.a = bd > 4.f && r.dashCd <= 0; } }
      else if (lenXZ(r.p) > 0.5f) { const V3 d = normXZ(r.p * -1.f); f.sx = -d.x; f.sy = d.z; }
      g.setInput(0, g.mini.ph == MiniPh::Play ? f : none); g.setInput(1, none); g.step(tune::SIM_DT); g.events.clear();
      if (s.ph == ColourPh::Drop && was == ColourPh::Call) { int safe = 0; for (int k = 0; k < FIELDS; k++) safe += !s.gone[k]; CHECK(safe >= 1 && safe < FIELDS); twists += s.rule == ColourRule::Not || s.rule == ColourRule::Change; }
      was = s.ph; if (s.round == 0) for (const MiniRunner& q : g.mini.r) CHECK(!q.out);
    }
    reader += g.mini.r[0].place <= 2; dozer += g.mini.r[1].place == 1; CHECK(g.mini.T < 39.f);
  }
  CHECK(reader >= 6); CHECK(dozer == 0); CHECK(twists >= 8);
}
