// The smallest agent there can be: it takes the last card, builds a legal deck and plays the first choice that isn't passing.
import readline from 'node:readline';
for await (const line of readline.createInterface({ input: process.stdin })) {
  const q = JSON.parse(line);
  if (q.type === 'hello') continue;
  let answer;
  if (q.type === 'pick') answer = { choice: q.cards.length - 1 };
  else if (q.type === 'deck') answer = { main: q.pool.map((c, i) => i).slice(0, 23), basics: [4, 4, 3, 3, 3] };
  else if (q.type === 'sideboard') answer = q.game === 2 ? { main: [...q.main.slice(1), q.pool.findIndex((c, i) => !q.main.includes(i))], basics: q.basics } : {};
  else if (q.type === 'play or draw') answer = { choice: 1 };
  else if (q.decision === 'yes or no') answer = { choice: q.options.findIndex((o) => o.text === 'No') };   // or Chain of Smog goes on forever
  else {
    if (q.view.players[1 - q.view.you].hand.some((c) => c.id)) throw new Error('the opponent\'s hand has IDs');
    answer = { choice: Math.max(0, q.options.findIndex((o) => ['play', 'attack', 'keep'].includes(o.kind) && (o.kind !== 'attack' || o.ids.length))) };
  }
  process.stdout.write(JSON.stringify(answer) + '\n');
}
