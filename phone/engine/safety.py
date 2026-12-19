"""Keeps the character child-friendly. The script is fixed; Haru's free answers are made before they
are heard, and an answer with one of these words in it is thrown away as soon as the word appears."""
from __future__ import annotations

import re

from .decision import normalize

# Whole words (with common endings).
WORDS = r"""fuck\w* motherfuck\w* shit\w* bullshit crap\w* ass asses asshole\w* arse\w* bitch\w* bastard\w* dick dicks
        dickhead\w* cock cocks pussy cunt\w* whore\w* slut\w* damn\w* goddamn\w* hell piss\w* wank\w* tits boob\w* penis\w*
        vagina\w* sex sexy sexual\w* porn\w* naked nude\w* rape\w* horny condom\w* nigg\w* fag fags faggot\w* retard\w* spastic
        kill kills killed killing killer\w* murder\w* suicid\w* die dies died dying dead death corpse\w* blood bloody bleed\w* gun
        guns pistol\w* rifle\w* shoot\w* stab stabb\w* knife knives weapon\w* bomb\w* terror\w* strangl\w* tortur\w* drown\w*
        drug drugs cocaine heroin weed cannabis marijuana vodka whiskey drunk beer\w* wine cigarette\w* smoking
        hitler nazi\w* holocaust jesus christ stupid idiot\w* moron\w* ugly hate\w* cancer"""
# Questions and topics a stranger on the phone shouldn't bring up with a child.
PHRASES = [r"your (?:home )?address", r"where (?:do|does|are) you live", r"where you live", r"which school", r"what school",
           r"your (?:last|full|real) name", r"your (?:phone )?number", r"your password", r"how old are you",
           r"are you (?:home )?alone", r"home alone", r"your (?:mum|mom|mother|father|dad|parents) (?:home|there)",
           r"meet (?:me|you) (?:at|in|after)", r"send me (?:a |your )?(?:photo|picture)s?", r"(?:dont|do not) tell (?:your|anyone)",
           r"our (?:little )?secret", r"credit card", r"take off your", r"your body",
           r"hang (?:my|your|him|her)self"]


_PATTERN = re.compile(rf"(?<![a-z])(?:{'|'.join(WORDS.split() + PHRASES)})(?![a-z])")


def unwanted(text):
    """The unwanted words in a text, normalized."""
    clean = re.sub(r"\s+", " ", re.sub(r"[^a-z0-9 ]", "", normalize(text)))
    return [m.group(0) for m in _PATTERN.finditer(clean)]
