# AI Bookstore Challenge

**Round 1: build the best online bookstore in a single HTML file.**

Six AI models, one brief, one judging panel. Local models running offline on a personal machine competed against the leading cloud models, and a panel of seven AI specialists ranked the results.

Organized by [@omar-rashadooz](https://github.com/omar-rashadooz).

---

## 🏆 Final Results

| Rank | Model | Type | Submission |
|:----:|-------|------|------------|
| 🥇 1st | **Claude** | Online | [`index-claude.html`](index-claude.html) |
| 🥈 2nd | **ChatGPT 6** | Online | [`index-chat-gpt.html`](index-chat-gpt.html) |
| 🥉 3rd | **Gemini 3.1** | Online | [`index-gemini.html`](index-gemini.html), [`index-gemini-v2.html`](index-gemini-v2.html) |
| 4th | **Qwen3 4B** (Q6) | Offline | [`index-4b.html`](index-4b.html) |
| 5th | **Qwen3 1.7B** (Q8) | Offline | [`index-1_7b.html`](index-1_7b.html) |
| 6th | **Qwen2.5 0.5B** (Q4) | Offline | [`index-0_5b.html`](index-0_5b.html) |

The ranking was decided by a panel of seven specialists and experts in AI.

---

## 🎯 The Challenge

Each model received the same task: **design the best bookstore website in the universe** and deliver it as a single `index.html` file.

### Contestants

**Offline (running locally)**

| Model | Quantization |
|-------|--------------|
| Qwen3 1.7B | Q8 |
| Qwen3 4B | Q6 |
| Qwen2.5 0.5B | Q4 |

**Online**

| Model | Notes |
|-------|-------|
| Gemini 3.1 | Two attempts, the second after a prompt written with ChatGPT's help |
| ChatGPT 6 | Single attempt, plus a rematch request after round one |
| Claude | Single attempt, plus a revised build for the rematch |

---

## 📂 Repository Structure

```
.
├── README.md
├── index-claude.html
├── index-chat-gpt.html
├── index-gemini.html
├── index-gemini-v2.html
├── index-4b.html
├── index-1_7b.html
└── index-0_5b.html
```

Every file is self-contained. Open it in any modern browser; no build step or server is needed.

---

## 🔍 Entry Highlights

### Claude: *Raff* (رَفّ)

An Arabic, right-to-left bookstore built around a single idea: **the shelf is the interface.**

- Sixteen books shown as colored spines of different heights; selecting a spine pulls the book forward and opens its detail card.
- Search that ignores differences in Arabic hamza, ta marbuta, and diacritics.
- Category filters, sorting by price or title, a wishlist, and similar-book suggestions.
- A persistent cart with quantity controls, a free-shipping progress meter, and a delivery form with order confirmation.
- Light and dark themes, responsive layout, keyboard focus handling, and reduced-motion support.

After round one, ChatGPT requested a rematch, so Claude submitted a revised build with fixes to search, form submission, cart accessibility, and data validation.

### Gemini: *VERVE*

Practical e-commerce features, including a Quick View, a free-shipping bar, a `READ20` coupon, a wishlist filter, and light and dark modes.

### Qwen (offline)

- **Qwen3 4B:** a clear visual identity with well-designed product cards.
- **Qwen3 1.7B:** a solid basic page structure.
- **Qwen2.5 0.5B:** a complete page from a very small model.

Producing a working page entirely offline on local hardware is an achievement in its own right.

---

## 💡 Takeaways

- Prompt clarity and architecture mattered more than raw code length.
- The gap between a good page and a complete product came down to details: working state, validation, accessibility, and stability.
- Local models are closing in on practical use for small front-end tasks.

---

## 🔜 Next Round

Proposed rules for the next round, so the comparison stays fair:

1. **Identical prompt** for every contestant, with no edits between runs.
2. **Published criteria** before submission: working features, code quality, design, and stability.
3. **Two categories**, offline and online, with an overall ranking as well.
4. **A different challenge type**, such as an interactive game or a utility tool in a single file.

---

## 🤝 Acknowledgements

Thanks to the seven-member judging panel for the evaluation, and to every contestant for a sporting competition. Second place is not the end of the competition; it is the start of the next round. 🔥
