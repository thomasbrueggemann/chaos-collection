"""Which of the scripted options did the caller mean? Pure Python, English.

`Matcher.match(text)` understands option words (also misheard or inflected), "the second one", "not the duck", "no, the straw!" and plain yes/no when one
option is clearly on the table. Whatever it can't settle is left to the language model
(see real.py) or to asking again.
"""
from __future__ import annotations

import difflib
import re
import unicodedata
from dataclasses import dataclass
from typing import Optional

YES = set("yes yeah yep yup yess yay sure okay ok alright absolutely definitely please do fine uhhuh".split())
NO = set("no nope nah never nooo noo".split())
NEGATE = set("not dont never without no isnt wont cant".split())
STOP = set(("a an the to it its is are be i im you we me my your our us he she they them this that of in on at and or "
              "for with want would like lets let please do dont can could should shall will get got have take make "
              "give call one some so just um uh er oh well then think thing go now here up by say something all "
              "youre theyre her him his yes no not").split())
# Nobody has decided anything yet. Never let the language model guess from these.
UNDECIDED = ["dont know", "not sure", "no idea", "dunno", "say that again", "say it again", "who are you", "who is this", "i cant hear"]
SMALL_TALK = set("what who why huh hello hi hey hm hmm um uh mhm thanks thank you".split())
# "What colour is the button?" wants to know something; it is a choice only if it names one ("How about the straw?")
QUESTION = re.compile(r"^(?:what|how|why|who|when|where|is|are|does|did|do you)\b(?! about| if)")
ORDINALS = [("first",), ("second", "middle"), ("third",)]
LAST = {"last"}
ARTICLES = set("a an the some um uh oh please".split())
COUNTING = {"one": 0, "two": 1, "three": 2, "1": 0, "2": 1, "3": 2}
NUMBER_WORDS = {"number", "option", "answer"}
SUFFIXES = ("ing", "est", "ers", "ed", "er", "es", "e", "s")


def normalize(text):
    text = "".join(c for c in unicodedata.normalize("NFD", (text or "").lower()) if not unicodedata.combining(c))
    return text.replace("'", "").replace("’", "").replace("-", " ")


def words(text):
    return re.findall(r"[a-z]+|\d+", normalize(text))


def stem(word):
    for suffix in SUFFIXES:
        if word.endswith(suffix) and len(word) - len(suffix) >= 4:
            return word[: -len(suffix)]
    return word


def similarity(heard, wanted):
    """0..1: how much a heard word is the wanted word."""
    if heard == wanted:
        return 1.0
    a, b = stem(heard), stem(wanted)
    if a == b:
        return 0.95
    short = min(len(a), len(b))
    if short >= 4 and short >= 0.7 * max(len(a), len(b)) and (a.startswith(b) or b.startswith(a)):
        return 0.9
    if len(b) >= 4 and b in heard:
        return 0.85  # "bubblebath"
    if short >= 4:
        ratio = difflib.SequenceMatcher(None, heard, wanted).ratio()
        if ratio >= 0.78 and heard[0] == wanted[0] or ratio >= 0.86:
            return ratio * 0.85
    return 0.0


# Rough English spelling -> sound, good enough to compare a misheard word with the few words in question.
_SOUNDS = [("tch", "C"), ("sch", "S"), ("igh", "i"), ("ough", "o"), ("eau", "o"), ("sh", "S"), ("ch", "C"), ("th", "T"), ("ph", "f"),
           ("ck", "k"), ("qu", "kw"), ("wh", "w"), ("wr", "r"), ("kn", "n"), ("gn", "n"), ("ng", "N"), ("gh", ""), ("ee", "i"), ("ea", "i"),
           ("ie", "i"), ("oo", "u"), ("ou", "o"), ("ow", "o"), ("au", "o"), ("aw", "o"), ("al", "ol"), ("ai", "e"), ("ay", "e"), ("ei", "e"),
           ("ce", "s"), ("ci", "si"), ("cy", "si"), ("x", "ks"), ("c", "k"), ("q", "k"), ("y", "i"), ("z", "s"), ("j", "J")]
_ALIKE = [set("pbtdkg"), set("mnN"), set("fvsSCTJ"), set("lrw"), set("aeiou")]


def sounds(word):
    if len(word) > 3 and word.endswith("e") and word[-2] not in "aeiou":
        word = word[:-1]
    out, at = "", 0
    while at < len(word):
        for spelling, sound in _SOUNDS:
            if word.startswith(spelling, at):
                out += sound
                at += len(spelling)
                break
        else:
            out += word[at]
            at += 1
    return re.sub(r"(.)\1", r"\1", out)


def sounds_like(heard, wanted):
    """0..1 for two sequences from `sounds`."""
    def swap(a, b):
        return 0.0 if a == b else 0.45 if any(a in g and b in g for g in _ALIKE) else 1.0

    def drop(a):
        return 0.5 if a in "aeiouhw" else 0.8
    row = [0.0]
    for b in wanted:
        row.append(row[-1] + drop(b))
    for a in heard:
        old, row = row, [row[0] + drop(a)]
        for j, b in enumerate(wanted, 1):
            row.append(min(old[j] + drop(a), row[j - 1] + drop(b), old[j - 1] + swap(a, b)))
    return max(0.0, 1 - row[-1] / max(1, len(heard), len(wanted)))


NUMBERS = {"100": "hundred", "500": "fivehundred", "1": "one", "2": "two", "3": "three"}


def without(heard, own):
    """`heard` without the words that (nearly) match `own` in the same order: what is left when a
    character hears itself through the loudspeaker."""
    a, b = [sounds(NUMBERS.get(w, w)) for w in heard], [sounds(NUMBERS.get(w, w)) for w in own]
    best = [[0.0] * (len(b) + 1) for _ in range(len(a) + 1)]
    like = [[sounds_like(x, y) for y in b] for x in a]
    for i in range(len(a) - 1, -1, -1):
        for j in range(len(b) - 1, -1, -1):
            best[i][j] = max(best[i + 1][j], best[i][j + 1], best[i + 1][j + 1] + like[i][j] if like[i][j] >= 0.6 else 0.0)
    rest, i, j = [], 0, 0
    while i < len(a):
        if j < len(b) and like[i][j] >= 0.6 and best[i][j] == best[i + 1][j + 1] + like[i][j]:
            i, j = i + 1, j + 1
        elif j < len(b) and best[i][j] == best[i][j + 1]:
            j += 1
        else:
            rest.append(heard[i])
            i += 1
    return rest


@dataclass
class Match:
    option: Optional[str]
    confidence: float
    reason: str = ""
    rejected: tuple = ()


class Matcher:
    def __init__(self, options):
        self.ids = [o["id"] for o in options]
        self.yes, self.no = YES, NO
        self.negate, self.stop = NEGATE, STOP
        self.named = {o["id"]: {w for w in words(english(o.get("label"))) if w not in STOP} for o in options}
        self.keywords = {}  # option -> {word: weight}
        self.phrases = {}
        for option in options:
            table, phrases = {}, []
            hints = list(english(option.get("hints"), []))
            for text, weight in [(english(option.get("label")), 1.0), (option["id"], 0.6)] \
                    + [(h, 1.0) for h in hints]:
                parts = words(text)
                content = [w for w in parts if w not in self.stop] or (parts if len(parts) == 1 else [])
                if len(parts) > 1 and text in hints:
                    phrases.append(parts)
                for word in content:
                    if weight:
                        table[word] = max(table.get(word, 0), weight if len(content) == 1 else 0.6 * weight)
            self.keywords[option["id"]] = table
            self.phrases[option["id"]] = phrases
        self.targets = {}
        for option in options:
            spoken = [english(option.get("label")), *english(option.get("hints"), [])]
            found = [[w for w in words(text) if w not in ARTICLES] for text in spoken]
            found += [[w] for w in self.keywords[option["id"]]]
            self.targets[option["id"]] = {"".join(map(sounds, f)) for f in found if f}
        # A word that belongs to several options says little.
        for option, table in self.keywords.items():
            for word in table:
                others = sum(any(similarity(word, w) >= 0.9 for w in t) for o, t in self.keywords.items() if o != option)
                if others:
                    table[word] *= 0.3
        self.yes_no_options = any((self.yes | self.no) & set(t) for t in self.keywords.values())

    def mentioned(self, text):
        """Options named in a text, strongest first."""
        scores = self._scores(words(text))
        return [o for o, s in sorted(scores.items(), key=lambda kv: -kv[1]) if s >= 0.5]

    def near(self, text):
        """The one option whose words sound very much like a short, misheard answer, or None."""
        tokens = [t for t in words(text) if t not in ARTICLES]
        if self.yes_no_options or not 1 <= len(tokens) <= 3:
            return None
        heard = "".join(map(sounds, tokens))
        ranked = sorted(((max((sounds_like(heard, target) for target in targets), default=0.0), option)
                         for option, targets in self.targets.items()), reverse=True)
        if len(heard) < 4 or len(ranked) < 2 or ranked[0][0] < 0.8 or ranked[0][0] - ranked[1][0] < 0.15:
            return None     # tiny words sound like everything
        return ranked[0][1]

    def _scores(self, tokens):
        scores = {}
        joined = " " + " ".join(tokens) + " "
        for option, table in self.keywords.items():
            total = 0.0
            best = 0.0
            for word, weight in table.items():
                hit = max((similarity(t, word) for t in tokens if t not in self.stop or t in table), default=0.0)
                total += 0.25 * hit * weight
                best = max(best, hit * weight)
            for phrase in self.phrases[option]:
                if " " + " ".join(phrase) + " " in joined:
                    best = max(best, 1.1)
            scores[option] = best + min(0.4, max(0.0, total - 0.25 * best))
        return scores

    def _refused(self, tokens, refusal):
        """"We don't need help", "no pizza": a no right in front of what another option is about."""
        for at, token in enumerate(tokens):
            if token in self.negate | {"no"}:
                for word in tokens[at + 1:at + 3]:
                    for option, table in self.keywords.items():
                        if option != refusal and word not in self.stop and max((similarity(word, w) * v for w, v in table.items()), default=0) >= 0.5:
                            return True
        return False

    def _clauses(self, text):
        marked = re.sub(r"[,.!?;:]|\b(but|instead|rather|no wait|wait)\b", " | ", normalize(text))
        result = []
        for part in marked.split("|"):
            tokens = re.findall(r"[a-z]+|\d+", part)
            # "no the straw": the no answers something else, it doesn't negate the straw
            if len(tokens) > 1 and tokens[0] in self.no and tokens[1] in self.stop | {"pull", "call"} and tokens[1] not in self.negate:
                result.append(tokens[:1])
                tokens = tokens[1:]
            if tokens:
                result.append(tokens)
        return result

    def match(self, text, proposal=None):
        """`proposal`: option the character has just asked about, if it was exactly one."""
        clauses = self._clauses(text)
        if not clauses:
            return Match(None, 0.0, "silence")
        tokens = [t for c in clauses for t in c]
        if len(tokens) > 3 and len(set(tokens)) <= len(tokens) // 4:
            tokens = list(dict.fromkeys(tokens))  # "no no no no"
        if self.yes_no_options:
            refusal = next((o for o in self.ids if self.no & set(self.keywords[o])), None)
            if refusal and any(self._refused(clause, refusal) for clause in clauses):
                return Match(refusal, 0.85, "refused")
            return self._plain(self._scores([t for c in clauses for t in c]), "word")
        wanted, rejected = {}, set()
        for clause in clauses:
            scores = self._scores(clause)
            negative = any(t in self.negate for t in clause)
            for option, score in scores.items():
                if negative and score >= 0.5:
                    rejected.add(option)
                elif not negative:
                    # Later clauses win: "the ambulance... no, the straw!"
                    wanted[option] = max(0.85 * wanted.get(option, 0), score)
        wanted = {o: (0 if o in rejected and s < 0.5 else s) for o, s in wanted.items()}
        result = self._plain(wanted, "word")
        if result.option and QUESTION.search(" ".join(tokens)) and not self.named[result.option] & set(tokens):
            return Match(None, 0.0, "unclear")
        if result.option:
            return Match(result.option, result.confidence, "word", tuple(rejected))
        if max(wanted.values(), default=0) >= 0.5:
            return Match(None, 0.0, "several", tuple(rejected))
        ordinal = self._ordinal(tokens)
        if ordinal:
            return Match(ordinal, 0.85, "ordinal")
        spoken = " ".join(tokens)
        if any(phrase in spoken for phrase in UNDECIDED) or all(t in SMALL_TALK for t in tokens):
            return Match(None, 0.0, "undecided")
        left = [o for o in self.ids if o not in rejected]
        if rejected and len(left) == 1:
            return Match(left[0], 0.75, "only one left", tuple(rejected))
        said_yes, said_no = any(t in self.yes for t in tokens), any(t in self.no for t in tokens)
        if proposal in self.ids and said_yes != said_no:
            if said_yes:
                return Match(proposal, 0.8, "yes")
            left = [o for o in left if o != proposal]
            return Match(left[0], 0.7, "no") if len(left) == 1 else Match(None, 0.0, "no", (proposal,))
        return Match(None, 0.0, "yes or no" if said_yes or said_no else "unclear", tuple(rejected))

    def _ordinal(self, tokens):
        for index, names in enumerate(ORDINALS):
            if index < len(self.ids) and any(t in names for t in tokens):
                return self.ids[index]
        if any(t in LAST for t in tokens):
            return self.ids[-1]
        counts = [COUNTING[t] for t in tokens if t in COUNTING]
        if len(counts) == 1 and counts[0] < len(self.ids) and (len(tokens) <= 2 or NUMBER_WORDS & set(tokens)):
            return self.ids[counts[0]]
        return None

    @staticmethod
    def _plain(scores, reason):
        ranked = sorted(scores.items(), key=lambda kv: -kv[1])
        if not ranked or ranked[0][1] < 0.5:
            return Match(None, 0.0, "unclear")
        first, second = ranked[0][1], ranked[1][1] if len(ranked) > 1 else 0.0
        if first - second < 0.12:
            return Match(None, 0.0, "several")
        return Match(ranked[0][0], round(min(0.97, 0.45 + 0.3 * first + 0.25 * (first - second)), 2), reason)


def english(value, default=""):
    """The contract's {"en": ..} shape, or a plain value."""
    if isinstance(value, dict):
        return value.get("en") or default
    return value or default
