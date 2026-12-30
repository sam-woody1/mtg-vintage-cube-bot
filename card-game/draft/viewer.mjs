// Reads the draft database in a browser:  node viewer.mjs [database] [port]
// It only reads, and only this computer can open it.
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import { DatabaseSync } from 'node:sqlite';
import { fileURLToPath } from 'node:url';

const file = process.argv[2] ?? path.join(path.dirname(fileURLToPath(import.meta.url)), '..', '..', 'draft-data', 'drafts.db');
const port = Number(process.argv[3] ?? 8181);
if (!fs.existsSync(file)) { console.error(`There is no database at ${file} yet. Run a draft first.`); process.exit(1); }
const db = new DatabaseSync(file, { readOnly: true });
const all = (sql, ...values) => db.prepare(sql).all(...values);
const one = (sql, ...values) => all(sql, ...values)[0];

const safe = (value) => String(value ?? '').replace(/[&<>"]/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;' })[c]);
const table = (heads, rows) => `<div class=wide><table><tr>${heads.map((h) => `<th>${h}</th>`).join('')}</tr>${rows.map((r) => `<tr>${r.map((c) => `<td>${c}</td>`).join('')}</tr>`).join('')}</table></div>`;
const link = (to, label) => `<a href="${to}">${safe(label)}</a>`;
const fold = (title, body, open = false) => (body ? `<details${open ? ' open' : ''}><summary>${title}</summary><pre>${safe(body)}</pre></details>` : '');
const count = (n) => Number(n ?? 0).toLocaleString('en-US');

const page = (title, body, trail = []) => `<!doctype html><html lang=en><meta charset=utf-8><meta name=viewport content="width=device-width"><title>${safe(title)}</title><style>
:root{color-scheme:light dark;--line:light-dark(#d8d8d2,#3a3a3a);--soft:light-dark(#f4f4ef,#242424);--accent:light-dark(#1d5fa8,#7db4ee);--good:light-dark(#e2f1e2,#1f3a24)}
body{font:15px/1.5 system-ui,sans-serif;max-width:1100px;margin:0 auto;padding:20px}a{color:var(--accent)}h1{font-size:24px;margin:.4em 0}h2{font-size:18px;margin:1.6em 0 .5em}
table{border-collapse:collapse;font-variant-numeric:tabular-nums}td,th{text-align:left;padding:5px 12px 5px 0;border-bottom:1px solid var(--line);vertical-align:top}th{font-weight:600}.wide{overflow-x:auto}
pre{white-space:pre-wrap;overflow-wrap:anywhere;background:var(--soft);padding:10px;border-radius:6px;font-size:13px;margin:6px 0}summary{cursor:pointer;color:var(--accent)}
article{border-top:1px solid var(--line);padding:12px 0}article p{margin:4px 0;white-space:pre-line}.small{font-size:13px;opacity:.75}.chosen{background:var(--good);border-radius:4px;padding:1px 6px;font-weight:600}li.took{font-weight:600}ol{margin:4px 0}
form{margin:10px 0}</style><nav class=small>${[link('/', 'Drafts'), link('/results', 'All results'), ...trail].join(' / ')}</nav><h1>${safe(title)}</h1>${body}`;

const seatName = (run, seat) => (seat < 0 ? 'bye' : `seat ${seat} (${one('SELECT agent FROM seats WHERE run_id = ? AND seat = ?', run, seat)?.agent})`);

function drafts() {
  const rows = all("SELECT r.*, (SELECT group_concat(agent, ', ') FROM (SELECT agent FROM seats WHERE run_id = r.id ORDER BY seat)) agents FROM runs r ORDER BY id DESC");
  return page('Drafts', rows.length ? table(['Draft', 'Started (UTC)', 'Status', 'Agents'], rows.map((r) => [link(`/draft/${r.id}`, `Draft ${r.id}`), safe(r.started), safe(r.status) + (r.note ? `<br><span class=small>${safe(r.note)}</span>` : ''), safe(r.agents)])) : '<p>No drafts yet.</p>');
}

function draft(id) {
  const run = one('SELECT * FROM runs WHERE id = ?', id);
  if (!run) return null;
  const standings = all('SELECT * FROM standings WHERE run_id = ? ORDER BY match_wins DESC, game_wins DESC, seat', id);
  const matches = all('SELECT * FROM matches WHERE run_id = ? ORDER BY round, number', id);
  const games = all('SELECT g.*, m.id AS match FROM games g JOIN matches m ON m.id = g.match_id WHERE m.run_id = ? ORDER BY g.number', id);
  return page(`Draft ${id}`, `<p>${safe(run.status)}${run.note ? `: ${safe(run.note)}` : ''}. Seed ${run.seed}.</p>
<h2>Standings</h2>${table(['Seat', 'Agent', 'Matches', 'Games', 'Decisions', 'Tokens'], standings.map((s) => [link(`/draft/${id}/seat/${s.seat}`, `Seat ${s.seat}`), safe(s.agent), `${s.match_wins}-${s.match_losses}`, `${s.game_wins}-${s.game_losses}`, count(s.decisions), count(s.tokens)]))}
<h2>Matches</h2>${table(['Round', 'Players', 'Score', 'Games'], matches.map((m) => [m.round, `${safe(seatName(id, m.seat_a))} v ${safe(seatName(id, m.seat_b))}`, m.winner === null ? 'being played' : `${m.wins_a}-${m.wins_b}`,
    games.filter((g) => g.match === m.id).map((g) => `${link(`/game/${g.id}`, `Game ${g.number}`)} <span class=small>${g.ending ? `${g.winner < 0 ? safe(g.ending) : `won by seat ${g.winner}`}, turn ${g.turns}` : 'being played'}</span>`).join('<br>')]))}`);
}

function decision(d, calls) {
  const options = JSON.parse(d.options ?? '[]'), chosen = JSON.parse(d.answer).choice;
  const list = options.length ? `<details><summary>${options.length} choices</summary><ol start=0>${options.map((o, i) => `<li${i === chosen ? ' class=took' : ''}>${safe(o)}</li>`).join('')}</ol></details>` : '';
  const spent = calls.reduce((sum, c) => sum + (c.input_tokens ?? 0) + (c.output_tokens ?? 0), 0);
  return `<article id=d${d.id}><p class=small>Seat ${d.seat}${d.phase === 'game' ? `, turn ${d.turn}, ${safe(d.step)}: ${safe(d.kind)}` : `, ${safe(d.key)}`}${calls.length ? `, ${d.seconds.toFixed(1)} s, ${count(spent)} tokens` : ''}</p>
<p><span class=chosen>${safe(d.chosen)}</span></p>${d.thoughts ? `<p>${safe(d.thoughts)}</p>` : ''}${fold('What it saw happen', d.events)}${fold('The game as it saw it', d.state)}${fold('What it could not see', d.hidden)}${list}${fold('New notes', d.notes)}${calls.map((c, i) =>
    fold(`Message to ${safe(c.model)}${calls.length > 1 ? ` ${i + 1}` : ''}${c.error ? `: ${safe(c.error)}` : ''}`, `${c.prompt}\n\n===== REPLY =====\n${c.reply}${c.reasoning ? `\n\n===== REASONING =====\n${c.reasoning}` : ''}`)).join('')}</article>`;
}
function decisions(rows) {
  const calls = Map.groupBy(rows.length ? all(`SELECT * FROM model_calls WHERE decision_id BETWEEN ? AND ? ORDER BY id`, Math.min(...rows.map((d) => d.id)), Math.max(...rows.map((d) => d.id))) : [], (c) => c.decision_id);
  return rows.map((d) => decision(d, calls.get(d.id) ?? [])).join('');
}

function seat(run, number) {
  const s = one('SELECT * FROM seats WHERE run_id = ? AND seat = ?', run, number);
  if (!s) return null;
  const cards = all('SELECT * FROM deck_cards WHERE run_id = ? AND seat = ? ORDER BY card', run, number);
  const list = (main) => cards.filter((c) => c.main === main).map((c) => (c.copies > 1 ? `${c.copies} ` : '') + c.card).join(', ');
  const failed = all('SELECT * FROM model_calls WHERE run_id = ? AND seat = ? AND decision_id IS NULL ORDER BY id DESC LIMIT 20', run, number);
  return page(`Seat ${number}: ${s.agent}`, `<h2>Deck</h2><p>${safe(list(1)) || 'Not built yet.'}</p>${fold('Sideboard', list(0))}${fold('The whole notebook: draft log, deck and notes', s.notebook || '(empty)', true)}
${failed.length ? `<h2>Requests that failed</h2>${failed.map((c) => fold(`${safe(c.at)}: ${safe(c.error || 'unusable answer')}`, `${c.prompt}\n\n===== REPLY =====\n${c.reply}`)).join('')}` : ''}
<h2>Draft and deck</h2>${decisions(all("SELECT * FROM decisions WHERE run_id = ? AND seat = ? AND phase <> 'game' ORDER BY id", run, number))}`, [link(`/draft/${run}`, `Draft ${run}`)]);
}

function game(id, only) {
  const g = one('SELECT g.*, m.run_id, m.seat_a, m.seat_b, m.round FROM games g JOIN matches m ON m.id = g.match_id WHERE g.id = ?', id);
  if (!g) return null;
  const seats = [g.seat_a, g.seat_b], rows = all('SELECT * FROM decisions WHERE game_id = ? AND (? < 0 OR seat = ?) ORDER BY number', id, only, only);
  const moves = all('SELECT * FROM moves WHERE game_id = ? ORDER BY number', id);
  return page(`Round ${g.round}, game ${g.number}`, `<p>${seats.map((s) => link(`/draft/${g.run_id}/seat/${s}`, seatName(g.run_id, s))).join(' v ')}. Seat ${g.first_seat} went first. ${g.ending ? (g.winner < 0 ? safe(g.ending) : `Seat ${g.winner} won on turn ${g.turns}, at ${g.life_a} to ${g.life_b} life.`) : 'Being played.'}</p>
<p>Show ${[link(`/game/${id}`, 'both players'), ...seats.map((s) => link(`/game/${id}?seat=${s}`, `only seat ${s}`))].join(', ')}.</p>${fold('Every move, automatic ones too', moves.map((m) => `${m.number}. turn ${m.turn} ${m.step}, ${m.seat < 0 ? 'game' : `seat ${m.seat}`}: ${m.text}`).join('\n'))}${decisions(rows)}`, [link(`/draft/${g.run_id}`, `Draft ${g.run_id}`)]);
}

function results() {
  return page('All results', `<h2>Agents</h2>${table(['Agent', 'Drafts', 'Matches', 'Games', 'Games won', 'Tokens'], all('SELECT * FROM agent_results ORDER BY game_win_rate DESC').map((a) => [safe(a.agent), a.drafts, `${a.match_wins}-${a.match_losses}`, `${a.game_wins}-${a.game_losses}`, `${(100 * a.game_win_rate).toFixed(0)}%`, count(a.tokens)]))}
<h2>Cards</h2><p class=small>Win rate is for decks with the card in the main deck. It means little until a card has been played many times.</p>${table(['Card', 'Drafted', 'Average pick', 'Played', 'Games', 'Won'], all('SELECT * FROM card_results ORDER BY average_pick, card').map((c) => [safe(c.card), c.drafted, c.average_pick, c.played, `${c.game_wins ?? 0}-${c.game_losses ?? 0}`, c.played ? `${(100 * c.win_rate).toFixed(0)}%` : '']))}`);
}

http.createServer((request, response) => {
  const url = new URL(request.url, 'http://localhost'), at = url.pathname;
  let body = null, match;
  try {
    if (at === '/') body = drafts();
    else if (at === '/results') body = results();
    else if ((match = at.match(/^\/draft\/(\d+)$/))) body = draft(Number(match[1]));
    else if ((match = at.match(/^\/draft\/(\d+)\/seat\/(\d+)$/))) body = seat(Number(match[1]), Number(match[2]));
    else if ((match = at.match(/^\/game\/(\d+)$/))) body = game(Number(match[1]), Number(url.searchParams.get('seat') ?? -1));
    response.writeHead(body ? 200 : 404, { 'content-type': 'text/html; charset=utf-8' }).end(body ?? page('Not found', ''));
  } catch (error) { response.writeHead(500, { 'content-type': 'text/plain' }).end(String(error.stack)); }
}).listen(port, '127.0.0.1', () => console.log(`http://localhost:${port}`));
