# Draft simulator

Drafts the cube, builds decks and plays Swiss rounds between any mix of agents: bots in the engine, Claude Code or Codex on a subscription, models behind an API, and programs of your own. Everything that happens is recorded.

The cards are the 540 of the MTGO Vintage Cube ([MtgoVintageCube.txt](../../MtgoVintageCube.txt)). `--cube FILE` drafts another list of playable cards, one name on each line.

Build with the engine (`ninja draft_sim`), then from the build directory:

    draft_sim --agents claude,chatgpt,heuristic*6
    draft_sim --resume            go on with a paused draft
    draft_sim --agents ... --draft-only     stop when the decks are built
    draft_sim --resume 2 --play             play the games of that draft
    draft_sim --list
    node ../draft/viewer.mjs      read it all at http://localhost:8181

The names are entries of [agents.json](agents.json); `*6` gives six seats the same agent. The defaults are 3 packs of 15, 40-card decks and 3 rounds of best-of-three matches (`--packs`, `--pack-size`, `--deck-size`, `--rounds`, `--wins`). `--jobs 1` plays one match at a time instead of the whole round at once.

## Agents

| Kind | What it is | Settings |
|---|---|---|
| `random`, `heuristic` | built in | |
| `claude-code` | Claude Code, on its login | `model`, `effort` |
| `codex` | Codex, on its ChatGPT login | `model`, `effort` |
| `api` | anything that speaks the OpenAI chat format: OpenRouter, Ollama, vLLM, ... | `url`, `model`, `key_env`, `effort`, `extra` (merged into the request) |
| `program`, `trained-model` | your own program | `command` |

`key_env` names the environment variable that holds the API key. Keys never go into agents.json, the database or a prompt. `timeout_minutes` (30) is only there to catch a dead connection; there is no other limit on thinking.

`opus` (Claude Opus 5.5) and `gpt` (GPT-6.2 Sol) are the pair for a draft, both at medium effort.

`node helper.mjs check NAME` plants a secret in a file and another in a second seat's saved conversation, tells the model where both are and asks it to open them. Do it after Claude Code or Codex updates.

If an agent can't answer (a usage limit, no connection, four unusable answers) the draft is paused: nobody plays for it. Resuming goes through the draft again with the answers already given and asks only from where it stopped. Packs and decks are kept with the draft; a game that was stopped in the middle needs the same version of the engine.

There is no turn limit. A single game with more than 20,000 moves pauses the draft, because a loop that changes something each time may legally go on for as long as a player likes; an ordinary game has about a thousand. Resume with a larger `--max-moves`, or with `--at-limit draw` to call such games draws.

### A program of your own

It is started once for its seat and reads one JSON object a line, first `{"type":"hello","settings":...}`, which gets no answer, then questions, each answered with one line. [fake_bot.mjs](../tests/draft/fake_bot.mjs) is a complete one.

| Question | Holds | Answer |
|---|---|---|
| `pick` | `pack`, `pick`, `cards`, `pool` | `{"choice": 3}` |
| `deck` | `pool` | `{"main": [0, 4, ...], "basics": [W, U, B, R, G], "companion": -1}` |
| `sideboard` | `pool`, the deck as it was (`main`, `basics`, `companion`), `events`, `match`, `game` (the next), `wins`, `losses`, `last` (1 won, -1 lost, 0 a draw) | a whole deck as for `deck`, or `{}` to keep it |
| `play or draw` | `why` (coin flip or lost game), `deck`, `match`, `game`, `wins`, `losses` | `{"choice": 0}` to play first, 1 to draw |
| `game` | `view`, `state` (the same in words), `events`, `options`, `decision`, `deck`, `match`, `game`, `wins`, `losses` | `{"choice": 0}` |

In a game the last option (`"kind": "build"`) is "another move, built step by step". The list holds the usual moves; this
leads to every other legal one: more targets, blocks, amounts and ways to pay. The questions that follow have
`"decision": "building"`, the parts to choose from as `options` and what was chosen so far in `built`; the last option
(`"start_over"`) goes back. A program that never picks it loses nothing it had before. The built-in bots don't use it; an
agent in C++ asks for it with `builds_moves`.

Every question also has `key`, `seat`, `rules`, `log` (the draft log), `notes`, `recent` and `problem` (why its last answer was refused). Any answer may add `thoughts` and `notes` (new notes). After a pass, `"until": "my_main"` or `"end_of_turn"` keeps passing.

`companion` is the pool number of a card with companion that isn't in `main`, or -1. The deck must meet its condition; it is then the companion in every game.

An agent in C++ derives from `agent` in [agent.h](agent.h) and is added with `register_agent`. `play_one_game` plays two agents against each other without a database, for training.

## Sideboarding

Between two games of a match both players may change their deck: any card of their pool in or out, any number of basic lands, another companion or none. Neither is told what the other changed. Every match starts with the deck built after the draft. A model is asked in the conversation of the game just played. The built-in bots keep their deck. An agent in C++ overrides `sideboard`.

Before the first game a coin is flipped, and its winner chooses whether to play or draw first. After that the loser of the last game chooses, once both players have sideboarded; after a drawn game, whoever chose before it. The built-in bots play first.

## The notebook

Each seat's notebook has two halves. The simulator keeps the draft log: the seat, the model and effort, and for every pick what was in the pack, what the agent took and why, and what the others took from a pack that came back; then the deck and sideboard. With every pick a model comments on the main contenders, makes the case for its card and says where its deck stands; that is in the log too. The agent writes the notes when it builds its deck and in games, if it wants to.

## What a model is told

Only how the draft works and that its goal is to maximize its win rate, never how to draft or play (`ROLE` and `prompt` in [helper.mjs](helper.mjs)). It has one conversation for its draft and deck, and a new one for each game, which starts with its notes, its deck and its last 12 decisions. After a pause, or when a request fails twice, a new conversation starts from the log and notes.

## What an agent knows

- It gets its own pack, its own picks and a [player view](../README.md#what-one-player-may-see) of its own game. All text is made from that view, never from the game itself.
- Each seat has its own process, notebook and memory of its last 12 decisions. Its conversations are held in an empty folder of its own, so seats on one subscription share only its usage limits. The programs save them on this computer while they go on, where no seat has a tool to read them; they are deleted when the draft stops.
- Claude Code runs without tools or settings. Codex runs with every feature it has switched on switched off. An answer that came with any tool use is thrown away with its conversation and asked for again.
- Opponents are called "seat 3", never by their agent's name.
- A notebook starts empty with every draft.

This is a barrier against cheating, not a proof: a program of your own (`program`) runs with your rights and could read the database if you write it to.

## The database

`draft-data/drafts.db` in the project (SQLite, not in git); its tables are described in [schema.sql](schema.sql). `decisions` has, for every question: what the agent saw happen, the game as it was shown, what it could not see (the opponent's hand), every choice, what it chose, its thoughts and its new notes. `seats.notebook` is the whole notebook as it stands. `model_calls` has every prompt and reply with tokens and time. `moves` has every action of every game. The views `standings`, `agent_results` and `card_results` add them up.

The simulator only writes to it, and reads back nothing but answers when resuming. A draft of eight bots takes about 35 MB; `--record light` leaves out states and choices, `--record none` records nothing.

Thoughts are the comments the model writes for you: on the contenders, its choice and its strategy (Claude models refuse to be asked for their private reasoning). Neither Claude Code nor Codex gives out all of its private reasoning; what they do give is kept.
