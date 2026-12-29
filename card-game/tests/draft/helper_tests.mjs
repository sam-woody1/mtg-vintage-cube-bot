// Tests helper.mjs against a pretend API: the message it sends, and what it does when things go wrong.
import { spawn } from 'node:child_process';
import http from 'node:http';
import path from 'node:path';
import readline from 'node:readline';
import { fileURLToPath } from 'node:url';

const helper = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', '..', 'draft', 'helper.mjs');
let failed = 0, passed = 0;
const check = (what, good) => { good ? ++passed : ++failed; if (!good) console.log(`FAILED: ${what}`); };

let respond, requests = [];
const server = http.createServer((request, response) => {
  let body = '';
  request.on('data', (d) => { body += d; }).on('end', () => { requests.push({ headers: request.headers, url: request.url, body: JSON.parse(body) }); respond(response, requests.length); });
});
await new Promise((ready) => server.listen(0, '127.0.0.1', ready));
const url = `http://127.0.0.1:${server.address().port}/v1`;
const stream = (response, reply, more = {}) => {
  response.writeHead(200, { 'content-type': 'text/event-stream' });
  for (const part of [reply.slice(0, 7), reply.slice(7)]) response.write(`data: ${JSON.stringify({ model: 'pretend-1', choices: [{ delta: { content: part, ...more } }] })}\n\n`);
  response.end(`data: ${JSON.stringify({ choices: [], usage: { prompt_tokens: 50, completion_tokens: 9 } })}\n\ndata: [DONE]\n\n`);
};

async function ask(question, settings = {}, env = {}) { return (await askAll([question], settings, env))[0]; }
async function askAll(questions, settings = {}, env = {}) {
  requests = [];
  const child = spawn(process.execPath, [helper], { stdio: ['pipe', 'pipe', 'inherit'], env: { ...process.env, ...env } });
  const answers = readline.createInterface({ input: child.stdout })[Symbol.asyncIterator]();
  child.stdin.write(JSON.stringify({ type: 'hello', settings: { kind: 'api', url, model: 'pretend', retry_seconds: [0, 0], ...settings } }) + '\n');
  const given = [];
  for (const question of questions) {
    child.stdin.write(JSON.stringify(question) + '\n');
    given.push(JSON.parse((await answers.next()).value));
  }
  child.stdin.end();
  return given;
}

const rules = { seats: 8, packs: 3, pack_size: 15, deck_size: 40, rounds: 3, wins_needed: 2 };
const common = { seat: 3, rules, notes: 'my plan is blue', recent: [{ when: 'pack 1 pick 1', choice: 'Time Walk', thoughts: 'strong' }], problem: '' };
const pick = { ...common, type: 'pick', key: 'pick:1:2', pack: 1, pick: 2, cards: [{ text: 'Mana Drain {U}{U}' }, { text: 'Shock {R}' }], pool: [{ text: 'Time Walk {1}{U}' }] };
const game = { ...common, type: 'game', key: 'game:101:1:5', match: 101, game: 1, wins: 0, losses: 0, opponent: 'seat 6', deck: { Island: 9, 'Time Walk': 1 }, events: ['opponent: life 20 -> 18'], state: 'Turn 3', decision: 'priority', options: [{ kind: 'pass', text: 'Pass priority' }, { kind: 'play', text: 'Cast Time Walk #4' }] };
const logged = { ...pick, log: 'Seat: 3 of 8\nTook: Time Walk\nWhy: strong' };
const good = JSON.stringify({ thoughts: 'blue again', choice: 0, notes: 'new plan' });

respond = (r) => stream(r, good, { reasoning: 'hm' });
let a = await ask(pick, { key_env: 'PRETEND_KEY', effort: 'high' }, { PRETEND_KEY: 'k123' });
check('the answer comes through', a.choice === 0 && a.notes === 'new plan' && a.thoughts === 'blue again');
check('the call is reported', a.calls.length === 1 && a.calls[0].model === 'pretend-1' && a.calls[0].input_tokens === 50 && a.calls[0].reasoning === 'hmhm' && a.calls[0].reply === good);
check('the key goes in the header and nowhere else', requests[0].headers.authorization === 'Bearer k123' && !JSON.stringify([requests[0].body, a]).includes('k123'));
const sent = requests[0].body.messages.map((m) => m.content).join('\n');
check('the message has the pack, the pool, the notebook and the latest decisions', ['0. Mana Drain', '1. Shock', '- Time Walk {1}{U}', 'my plan is blue', 'pack 1 pick 1: Time Walk (strong)', 'seat 3 of 8'].every((t) => sent.includes(t)));
requests.length = 0;
a = await ask(logged);
check('a pick comes with the draft log', requests[0].body.messages[1].content.includes('Took: Time Walk\nWhy: strong') && !requests[0].body.messages[1].content.includes('YOUR LATEST DECISIONS'));
requests.length = 0;
await ask(pick, { key_env: 'PRETEND_KEY', effort: 'high' }, { PRETEND_KEY: 'k123' });
check('the form is sent', requests[0].body.response_format.json_schema.schema.required.includes('choice') && requests[0].body.reasoning_effort === 'high' && requests[0].url === '/v1/chat/completions');

respond = (r) => stream(r, `<think>long</think>Sure:\n\`\`\`json\n${JSON.stringify({ thoughts: 't', choice: 1, until: 'my_main', notes: null })}\n\`\`\``);
a = await ask(game);
check('JSON is found among other words', a.choice === 1 && a.until === 'my_main' && a.notes === null && a.calls[0].reasoning === 'long');
check('the game message', ['SINCE YOUR LAST DECISION:\nopponent: life 20 -> 18', '1. Cast Time Walk #4', '9 Island', 'against seat 6'].every((t) => requests[0].body.messages[1].content.includes(t)));

respond = (r) => stream(r, JSON.stringify({ thoughts: '', main: [0, 2], companion: 1, plains: 0, island: 9, swamp: 8, mountain: 0, forest: 0, notes: null }));
a = await ask({ ...common, type: 'deck', key: 'deck', pool: [{ text: 'A' }, { text: 'B' }, { text: 'C' }] });
check('a deck', JSON.stringify([a.main, a.basics, a.companion]) === '[[0,2],[0,9,8,0,0],1]');

// A draft is one conversation, a game another.
const words = (i) => requests[i].body.messages.map((m) => m.content);
const full = JSON.stringify({ options: [{ card: 'Shock', comment: 'cheap' }], explanation: 'blue again', strategy: 'open', choice: 0 });
const second = { ...logged, key: 'pick:1:3', pick: 3, cards: [{ text: 'Ponder {U}' }, { text: 'Opt {U}' }], pool: [...pick.pool, { name: 'Mana Drain', text: 'Mana Drain {U}{U}' }] };
respond = (r) => stream(r, full);
let many = await askAll([logged, second, { ...second, problem: 'the pick must be a number from the list' }, game, { ...game, key: 'game:101:1:6' }, { ...game, game: 2 }]);
check('what it weighed, why and its strategy are kept', many[0].thoughts === 'blue again\nOptions considered:\n- Shock: cheap\nStrategy: open' && many[0].notes === null);
check('a draft goes on in one conversation', words(1).length === 4 && words(1)[1] === words(0)[1] && words(1)[2] === full && words(1)[3].includes('0. Ponder') && !words(1)[3].includes('YOUR DRAFT SO FAR') && !words(1)[3].includes('Shock'));
check('a refused answer is told so', words(2).length === 6 && words(2)[5].includes('the pick must be a number'));
check('a game is a new conversation', words(3).length === 2 && words(3)[1].includes('9 Island') && words(3)[1].includes('my plan is blue') && !words(3).join().includes('Ponder'));
check('a game goes on in one conversation', words(4).length === 4 && !words(4)[3].includes('9 Island') && words(5).length === 2);
// Play or draw opens the game's conversation, and each thing is explained the first time it comes up.
const flip = { ...common, type: 'play or draw', key: 'first:101:1', match: 101, game: 1, wins: 0, losses: 0, opponent: 'seat 6', why: 'you won the coin flip', deck: game.deck };
const opening = { ...game, key: 'game:101:1:1', decision: 'opening hand' }, turn = { ...game, options: [...game.options, { kind: 'build', text: 'Another move' }] };
respond = (r) => stream(r, full);
many = await askAll([flip, opening, turn, turn]);
check('play or draw', many[0].choice === 0 && words(0)[1].includes('you won the coin flip') && words(0)[1].includes('9 Island'));
check('the game goes on in that conversation', words(1).length === 4 && !words(1)[3].includes('9 Island') && words(1)[3].includes('makes the mana for you') && !words(1)[3].includes('"until"'));
check('passing ahead and building are explained when they come up, once', words(2)[5].includes('"my_main" passes') && words(2)[5].includes('take the last choice and build it') && !words(2)[5].includes('makes the mana for you') && !words(3)[7].includes('"my_main" passes') && !words(3)[7].includes('build it'));

// Sideboarding goes on in the conversation of the game before it.
const side = { ...common, type: 'sideboard', key: 'side:101:2', match: 101, game: 2, wins: 0, losses: 1, last: -1, opponent: 'seat 6', events: ['you: life 2 -> 0'], pool: [{ text: 'A' }, { text: 'B' }, { text: 'C' }, { text: 'D' }], main: [0, 2], basics: [0, 9, 8, 0, 0], companion: -1 };
const swap = (more) => JSON.stringify({ explanation: 'B is better here', in: [1], out: [2], companion: 3, plains: 0, island: 10, swamp: 7, mountain: 0, forest: 0, notes: 'they are red', ...more });
respond = (r, n) => stream(r, n === 1 ? full : swap(n === 3 ? { in: [0] } : n === 4 ? { in: [], out: [] } : {}));
many = await askAll([game, side, side, side, { ...game, game: 2 }]);
check('cards are swapped', JSON.stringify([many[1].main, many[1].basics, many[1].companion, many[1].notes]) === '[[0,1],[0,10,7,0,0],3,"they are red"]');
check('a card that is in the deck can\'t go in, and changing nothing keeps the deck', JSON.stringify([many[2].main, many[3].main]) === '[[-1],[0,2]]');
check('sideboarding belongs to the game before it', words(1).length === 4 && words(1)[3].includes('you lost') && words(1)[3].includes('YOUR SIDEBOARD:\n1. B\n3. D') && words(1)[3].includes('9 island') && words(4).length === 2);
respond = (r, n) => (n === 2 || n === 3 ? r.writeHead(503).end('busy') : stream(r, full));
many = await askAll([logged, second]);
check('after two failures a new conversation starts from the log', requests.length === 4 && words(2).length === 4 && words(3).length === 2 && words(3)[1].includes('Took: Time Walk'));

respond = (r, n) => (n === 1 ? stream(r, 'I take Shock!') : stream(r, good));
a = await ask(pick);
check('an answer without JSON is asked for again, and kept', a.choice === 0 && a.calls.length === 2 && /JSON/.test(a.calls[0].error) && a.calls[0].reply === 'I take Shock!');

respond = (r) => (requests.at(-1).body.response_format ? r.writeHead(400).end('no schemas here') : stream(r, good));
a = await ask(pick);
check('a server without schemas gets the form in words', a.choice === 0 && requests.at(-1).body.messages[1].content.includes('must fit this schema'));

respond = (r) => r.writeHead(429).end('{"error":"slow down"}');
a = await ask(pick);
check('a usage limit stops at once', /^usage limit/.test(a.error) && requests.length === 1 && a.calls.length === 1);

respond = (r, n) => (n < 3 ? r.writeHead(503).end('busy') : stream(r, good));
a = await ask(pick);
check('a busy server is tried again', a.choice === 0 && a.calls.length === 3);

respond = (r) => r.writeHead(500).end('broken');
a = await ask(pick);
check('it gives up in the end', /500/.test(a.error) && requests.length === 3);

a = await ask(pick, { key_env: 'NO_SUCH_KEY_HERE' });
check('a missing key is named', /NO_SUCH_KEY_HERE/.test(a.error) && requests.length === 0);

server.close();
console.log(`${passed} passed, ${failed} failed`);
process.exit(failed ? 1 : 0);
