// Who is driven by which keys, and what the key caps say.
static void testKeys() {
  Input in; in.scripted = true; in.useKeyboard = true;
  Device kb0, kb1; kb0.id = DEV_KB0; kb1.id = DEV_KB1; kb0.keyboard = kb1.keyboard = true;
  auto press = [&](std::set<int> k) { in.keys = std::move(k); in.readKeyboard(kb0); in.readKeyboard(kb1); };
  // alone: both key sets and the space bar drive the one player
  for (int key : {KEY_W, KEY_UP}) { press({key}); CHECK(kb0.frame.sy == 1.f && kb1.frame.sy == 0.f); }
  for (int key : {KEY_F, KEY_PERIOD, KEY_KP_0, KEY_SPACE}) { press({key}); CHECK(kb0.frame.a && !kb1.frame.a); }
  press({KEY_W, KEY_UP}); CHECK(kb0.frame.sy == 1.f);
  press({KEY_W, KEY_RIGHT}); CHECK(std::fabs(std::hypot(kb0.frame.sx, kb0.frame.sy) - 1.f) < 1e-4f);
  press({KEY_W, KEY_DOWN}); CHECK(kb0.frame.sy == 0.f);
  // two people: one set each
  in.splitKeys = true;
  press({KEY_W, KEY_RIGHT, KEY_PERIOD}); CHECK(kb0.frame.sy == 1.f && kb0.frame.sx == 0.f && !kb0.frame.a && kb1.frame.sx == 1.f && kb1.frame.a);
  press({KEY_SPACE}); CHECK(!kb0.frame.a && !kb1.frame.a);
  // the caps show what is printed on the keyboard: on a German one the key at the place of Z says Y, and / says -
  const auto was = keyNameOf;
  keyNameOf = [](int k) -> std::string { return k == KEY_Z ? "y" : k == KEY_SLASH ? "-" : k == KEY_Q ? "\xc3\xb6" : ""; };
  CHECK(keyLabel(DEV_KB0, 4 + (int)Btn::CL) == "Y" && keyLabel(DEV_KB1, 4 + (int)Btn::B) == "-");
  CHECK(keyLabel(DEV_KB0, 4 + (int)Btn::L) == "Q" && keyLabel(DEV_KB0, 4 + (int)Btn::A) == "F" && keyLabel(DEV_KB0, 4 + (int)Btn::Z) == "SHIFT");   // no usable name: the usual letter
  keyNameOf = was;
}
