"""The little writer: Qwen3.5-4B (4 bit) thinks up what a character answers to what the child has just said.

It only ever sees one call: who the character is, what it asked, what was said. Its text is checked (words, length,
unwanted topics) before the voice speaks it, and Whisper checks the sound after that. If anything is wrong with a
line, nobody hears it: the script goes on instead. The network code is the one Haru is built on (haru_mlx).

Everything runs on the thread that loaded the model; `steps` is a generator of small pieces of work."""
from __future__ import annotations

import json
import re

from .safety import unwanted

TOP, WARMTH = 30, 0.7
LONGEST = 48             # tokens


class Writer:
    def __init__(self, model, tokenizer):
        self.model, self.tokenizer = model, tokenizer
        self.end = {i for i in (tokenizer.token_to_id("<|im_end|>"), tokenizer.token_to_id("<|endoftext|>")) if i is not None}
        self.cache = self.head = None       # the system text that has been read, and its state

    @classmethod
    def load(cls, folder):
        import mlx.core as mx
        import mlx.nn as nn
        from haru_mlx.lm_config import TextConfig
        from haru_mlx.models.qwen3_5 import Qwen3_5TextModel
        from tokenizers import Tokenizer
        config = json.loads((folder / "config.json").read_text())
        model = Qwen3_5TextModel(TextConfig.from_dict(config["text_config"]))
        size = config["quantization"]
        nn.quantize(model, group_size=size["group_size"], bits=size["bits"])
        prefix = "language_model.model."
        weights = {k[len(prefix):]: v for k, v in mx.load(str(folder / "model.safetensors")).items() if k.startswith(prefix)}
        # haru_mlx keeps projections of the same input in one matrix; the rows are quantized one by one, so they can be stacked.
        for number, kind in enumerate(config["text_config"]["layer_types"]):
            layer = f"layers.{number}."
            fused = [("mlp.gate_up", ("mlp.gate_proj", "mlp.up_proj")),
                     ("linear_attn.in_proj", tuple(f"linear_attn.in_proj_{x}" for x in ("qkv", "z", "b", "a"))) if kind == "linear_attention"
                     else ("self_attn.qkv", tuple(f"self_attn.{x}_proj" for x in "qkv"))]
            for name, parts in fused:
                for part in ("weight", "scales", "biases"):
                    weights[f"{layer}{name}.{part}"] = mx.concatenate([weights.pop(f"{layer}{p}.{part}") for p in parts])
        weights = list(weights.items())
        model.load_weights(weights, strict=True)
        model.compile()
        mx.eval(model.parameters())
        model.eval()
        return cls(model, Tokenizer.from_file(str(folder / "tokenizer.json")))

    def _read(self, text, cache):
        """Generator: feeds text, returns the last hidden state."""
        import mlx.core as mx
        ids, hidden = self.tokenizer.encode(text, add_special_tokens=False).ids, None
        for start in range(0, len(ids), 32):
            hidden = self.model(self.model.embed_tokens(mx.array([ids[start:start + 32]])), cache)
            mx.eval(hidden, [a for layer in cache for a in layer.arrays()])
            yield
        return hidden[:, -1]

    def learn(self, system):
        """Generator: reads who the character is, once per call."""
        cache = self.model.new_cache(1, self.model.norm.weight.dtype)
        yield from self._read(f"<|im_start|>system\n{system}<|im_end|>\n", cache)
        self.head, self.cache = system, cache

    def steps(self, talk, seed=0):
        """Generator: talk is [(role, text)], the last one by the child. Returns the raw text."""
        import mlx.core as mx
        from .steering import copy_cache
        cache = [copy_cache(layer) for layer in self.cache]
        text = "".join(f"<|im_start|>{role}\n{said}<|im_end|>\n" for role, said in talk)
        hidden = yield from self._read(text + "<|im_start|>assistant\n<think>\n\n</think>\n\n", cache)
        key, out = mx.random.key(seed), []
        for _ in range(LONGEST):
            scores = self.model.embed_tokens.as_linear(hidden)[0].astype(mx.float32)
            best = mx.argpartition(-scores, kth=TOP)[:TOP]
            key, draw = mx.random.split(key)
            token = int(best[mx.random.categorical(scores[best] / WARMTH, key=draw)])
            if token in self.end:
                break
            out.append(token)
            hidden = self.model(self.model.embed_tokens(mx.array([[token]])), cache)[:, -1]
            mx.eval(hidden, [a for layer in cache for a in layer.arrays()])
            yield
        return self.tokenizer.decode(out)


def tidy(text, longest=22, question=None):
    """The line as it may be spoken, or None. question: True/False if it must / must not ask something."""
    text = re.sub(r"\s+", " ", text.replace("’", "'").replace("“", "").replace("”", "").replace('"', "")).strip()
    text = re.sub(r"^[A-Z][\w ]{0,24}:\s*", "", text)                    # "You: ..."
    if re.search(r"\b(the|this) (child|kid|caller)\b|\bas an? (ai|assistant)\b|\bthe choices?\b|^you are \w+ \w+\.", text, re.I):
        return None                                                     # talks about its task
    text = re.sub(r"\*[^*]*\*|\([^)]*\)", "", text)                     # stage directions
    text = re.sub(r"[^A-Za-z0-9 ,.!?'\-]", "", text.replace("—", ", ").replace("–", ", "))
    text = re.sub(r"\s+([,.!?])", r"\1", re.sub(r"\s+", " ", text)).strip()
    sentences = re.findall(r"[^.!?]*[A-Za-z0-9][^.!?]*[.!?]+", text)    # whole sentences only
    if question:        # nothing after the last question; of several questions only that one counts
        last = max((i for i, s in enumerate(sentences) if s.endswith("?")), default=-1)
        sentences = sentences[:last + 1]
    kept, count = [], 0
    for sentence in (s.strip() for s in sentences):
        size = len(sentence.split())
        if count + size > longest:
            break
        if question is False and sentence.endswith("?"):
            continue
        kept.append(sentence)
        count += size
    line = " ".join(kept)
    if len(line.split()) < 2 or unwanted(line) or question and not line.endswith("?"):
        return None
    return line
