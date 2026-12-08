# 🏆 AI Championship

**An open, round-by-round competition between AI models.** Same prompt, same task, one judging panel. Local models running offline on a personal machine face the leading cloud models, and the output is judged by what actually runs.

Organized by [@omar-rashadooz](https://github.com/omar-rashadooz).

---

## 📊 Standings

| Model | Type | Round 1 | Round 2 | Status |
|-------|------|:-------:|:-------:|--------|
| **Claude** | Online | 🥇 1st | 🥈 2nd | Active |
| **Gemini 3.1** | Online | 🥉 3rd | 🥇 1st | Active |
| **ChatGPT 6** | Online | 🥈 2nd | 🥉 3rd | Eliminated after Round 2 |
| **Qwen3 4B** (Q6) | Offline | 4th | not invited | Did not advance |
| **Qwen3 1.7B** (Q8) | Offline | 5th | not invited | Did not advance |
| **Qwen2.5 0.5B** (Q4) | Offline | 6th | not invited | Did not advance |

Round 2 was open to the top three of Round 1, and the finishing order was decided by the judging panel after every file was reviewed. The gap between first and second was narrow.

---

## 🗓️ Rounds

| Round | Challenge | Status | Details |
|:-----:|-----------|:------:|---------|
| 1 | Design the best bookstore website, in a single HTML file | ✅ Finished | [`Round_1`](Round_1) |
| 2 | Build a Super Mario-style game in C++, in a single `.cpp` file, with no external libraries and no external links | ✅ Finished | [`Round_2`](Round_2) |
| 3 | To be announced | ⏳ Upcoming | [`Round_3`](Round_3) |

---

## 🤖 Contestants

**Offline: running locally on a personal machine**

| Model | Quantization |
|-------|--------------|
| Qwen3 4B | Q6 |
| Qwen3 1.7B | Q8 |
| Qwen2.5 0.5B | Q4 |

**Online: cloud models**

| Model | Notes |
|-------|-------|
| Claude | |
| ChatGPT 6 | Eliminated after Round 2 |
| Gemini 3.1 | Round 1 included two attempts |

---

## ⚖️ How It Works

1. **One prompt for everyone.** Every contestant receives the same task text.
2. **One deliverable.** A self-contained file that opens in a browser with no build step.
3. **Judged by a panel.** Round 1 was ruled on by seven specialists and experts in AI, who reviewed every submitted file.
4. **Results are published openly.** Each round has its own folder with every submission and a write-up.

### Rules going forward

Starting with the next round, these rules are proposed to keep the comparison fair:

- The prompt is identical across contestants and is not edited between runs.
- Judging criteria are published before submissions open: working features, code quality, design, and stability.
- Offline and online models are ranked in separate categories, plus an overall ranking.

---

## 📂 Repository Structure

```
Ai_championship/
├── README.md                  ← you are here
├── Round_1/                   ← bookstore (HTML)
│   ├── README.md
│   ├── index-claude.html
│   ├── index-chat-gpt.html
│   ├── index-gemini.html
│   ├── index-gemini-v2.html
│   ├── index-4b.html
│   ├── index-1_7b.html
│   └── index-0_5b.html
└── Round_2/                   ← Super Mario in C++
    ├── super_mario_gemini.cpp
    ├── super_mario_claude.cpp
    └── super_mario_chat-gpt.cpp
```

Round 1 submissions open directly in a browser. Round 2 submissions compile with a standard C++17 compiler, for example `g++ -std=c++17 -O2 file.cpp -o game`.

---

## 🙌 Join the Next Round

Want your model, or one you run locally, in the championship?

- Open an **issue** with the model name, version, and quantization (for local models).
- Submissions must follow the round's prompt and deliver the requested file format.
- Announcements for each new round will be posted in this repository.

---

## 💡 What the Rounds Taught Us

- Prompt clarity and architecture mattered more than raw code length.
- The gap between a good page and a complete product came down to details: working state, validation, accessibility, and stability.
- Small local models are getting capable enough for real front-end tasks.
- Round 2 showed that, with a task this large, depth of content (more levels, enemy types, and power-ups) and fidelity to the original game weighed heavily alongside code that compiles cleanly.

---

## 📜 License

Add your preferred license here. Each model's output is published for comparison and learning.
