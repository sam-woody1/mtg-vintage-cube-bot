// Plays random turns from random boards of cube cards in Forge (https://github.com/Card-Forge/forge,
// GPL-3.0, not part of this repository) and writes what happened, for compare_forge to check.
// See README.md in this folder.
import com.google.common.collect.Lists;
import forge.*;
import forge.ai.*;
import forge.card.*;
import forge.card.mana.*;
import forge.deck.Deck;
import forge.game.*;
import forge.game.ability.*;
import forge.game.ability.effects.CharmEffect;
import forge.game.card.*;
import forge.game.combat.*;
import forge.game.cost.*;
import forge.game.keyword.Keyword;
import forge.game.mana.Mana;
import forge.game.phase.PhaseType;
import forge.game.player.*;
import forge.game.replacement.ReplacementEffect;
import forge.game.spellability.*;
import forge.game.trigger.WrappedAbility;
import forge.game.zone.*;
import forge.gui.GuiBase;
import forge.item.IPaperCard;
import forge.localinstance.properties.ForgePreferences.FPref;
import forge.model.FModel;
import forge.util.MyRandom;
import forge.util.collect.*;
import org.apache.commons.lang3.tuple.ImmutablePair;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.*;
import java.util.function.*;
import java.util.stream.*;

public class ForgeTraces {
    static Random rng = new Random(1);
    static List<String> pool;
    static PrintStream out;

    static final class Stop extends RuntimeException { Stop(String why) { super(why, null, false, false); } }

    static int pick(int n) { return n <= 1 ? 0 : rng.nextInt(n); }
    static boolean coin() { return rng.nextBoolean(); }

    // One scenario: what has been written so far, and how many more actions to take.
    static class Run {
        final StringBuilder text = new StringBuilder();
        int steps;
        int turns;
        String before = "";      // the state before the action being tried
        String pending = null;   // its line, written once it is known to have worked
        int responses = 0;       // since the last state
        SpellAbility response = null;
        Run(int steps, int turns) { this.steps = steps; this.turns = turns; }
        void line(String s) { text.append(s).append('\n'); }
    }
    static Run run;

    static class Lobby extends LobbyPlayerAi {
        Lobby(String name) { super(name, null); }
        @Override public Player createIngamePlayer(Game game, int id) {
            Player p = new Player(getName(), game, id);
            p.setFirstController(new Controller(game, p, this));
            return p;
        }
        @Override public PlayerController createMindSlaveController(Player master, Player slave) {
            return new Controller(slave.getGame(), slave, this);
        }
    }

    // Every choice the rules leave open is made at random; what isn't overridden is Forge's AI's own choice.
    static class Controller extends PlayerControllerAi {
        Controller(Game g, Player p, LobbyPlayer lp) { super(g, p, lp); }

        @Override public List<SpellAbility> chooseSpellAbilityToPlay() {
            Game g = getGame();
            boolean mine = g.getPhaseHandler().isPlayerTurn(player);
            PhaseType phase = g.getPhaseHandler().getPhase();
            if (!g.getStack().isEmpty() || !mine || (phase != PhaseType.MAIN1 && phase != PhaseType.MAIN2)) {
                if (run.responses >= 2 || pick(mine ? 12 : 4) != 0) return null;
                return Driver.respond(g, player);
            }
            return Driver.next(g, player, phase);
        }
        @Override public boolean playChosenSpellAbility(SpellAbility sa) {
            if (sa.isLandAbility()) { if (sa.canPlay()) sa.resolve(); return true; }
            boolean response = run.response == sa;
            String line = "respond " + getGame().getPlayers().indexOf(player) + " " + Driver.describe(sa);
            boolean played = ComputerUtil.handlePlayingSpellAbility(player, sa, s -> target(s, true));
            StringBuilder targets = new StringBuilder();
            for (SpellAbility s = sa; s != null; s = s.getSubAbility())
                if (s.usesTargeting()) for (GameObject o : s.getTargets()) targets.append(" => ").append(o.toString().replace('\n', ' '));
            line += targets;
            if (!response && run.pending != null) run.pending += targets;
            if (response) {
                run.response = null;
                if (!played) throw new Stop("response failed");
                run.line(line);
                ++run.responses;
            }
            return played;
        }

        // Random targets for the whole chain. False if some part can't be given its least number of targets.
        boolean target(SpellAbility root, boolean mandatory) {
            boolean ok = true;
            for (SpellAbility s = root; s != null; s = s.getSubAbility()) {
                if (!s.usesTargeting()) continue;
                if (s.getActivatingPlayer() == null) s.setActivatingPlayer(player);
                s.resetTargets();
                int min = s.getMinTargets(), max = s.getMaxTargets();
                int want = max > min ? min + pick(Math.min(max, min + 3) - min + 1) : min;
                if (s.isDividedAsYouChoose()) want = Math.min(want, Math.max(1, s.getStillToDivide()));
                for (int i = 0; i < want; ++i) {
                    List<GameObject> options = new ArrayList<>();
                    for (GameObject o : s.getTargetRestrictions().getAllCandidates(s))
                        if (!s.getTargets().contains(o) && s.canTarget(o) && !(o instanceof Card c && c.isInZone(ZoneType.Stack))) options.add(o);
                    if (s.getTargetRestrictions().getZone() != null && s.getTargetRestrictions().getZone().contains(ZoneType.Stack))
                        for (SpellAbilityStackInstance si : s.getHostCard().getGame().getStack())
                            if (s.canTargetSpellAbility(si.getSpellAbility()) && !s.getTargets().contains(si.getSpellAbility()))
                                options.add(si.getSpellAbility());
                    if (options.isEmpty()) break;
                    s.getTargets().add(options.get(pick(options.size())));
                }
                if (s.isDividedAsYouChoose() && s.getTargets().size() > 0) {
                    int left = s.getStillToDivide(), n = s.getTargets().size(), i = 0;
                    for (GameObject o : Lists.newArrayList(s.getTargets())) {
                        int part = ++i == n ? left : 1 + pick(left - (n - i));
                        s.addDividedAllocation(o, part);
                        left -= part;
                    }
                }
                if (!s.isTargetNumberValid()) ok = false;
            }
            return ok;
        }
        boolean prepare(SpellAbility sa) {
            sa.setActivatingPlayer(player);
            if (sa.getApi() == ApiType.Charm) {
                if (!CharmEffect.makeChoices(sa)) return false;
            }
            if (sa.hasParam("TargetingPlayer")) {
                Player chooser = AbilityUtils.getDefinedPlayers(sa.getHostCard(), sa.getParam("TargetingPlayer"), sa).get(0);
                sa.setTargetingPlayer(chooser);
                return chooser.getController().chooseTargetsFor(sa);
            }
            return target(sa, true);
        }
        @Override public boolean chooseTargetsFor(SpellAbility sa) { return target(sa, true); }
        @Override public void orderAndPlaySimultaneousSa(List<SpellAbility> all) {
            List<SpellAbility> order = new ArrayList<>(all);
            Collections.shuffle(order, rng);
            for (SpellAbility sa : order) {
                if (sa.isTrigger() && !sa.isCopied()) {
                    if (prepare(sa)) ComputerUtil.playStack(sa, player, getGame());
                } else super.orderAndPlaySimultaneousSa(Lists.newArrayList(sa));
            }
        }
        @Override public boolean playTrigger(Card host, WrappedAbility w, boolean mandatory) {
            if (!prepare(w)) return false;
            return ComputerUtil.playNoStack(w.getActivatingPlayer(), w, getGame(), true);
        }
        @Override public boolean playSaFromPlayEffect(SpellAbility sa) {
            if (!sa.getPayCosts().isMandatory() && coin()) return false;
            if (sa.isLandAbility()) { sa.resolve(); return true; }
            if (!prepare(sa)) return false;
            return ComputerUtil.playStack(sa, player, getGame());
        }
        @Override public boolean confirmTrigger(WrappedAbility w) { return w.isMandatory() || coin(); }
        @Override public boolean confirmAction(SpellAbility sa, PlayerActionConfirmMode mode, String message, List<String> options, Card card, Map<String, Object> params) { return coin(); }
        @Override public boolean confirmReplacementEffect(ReplacementEffect r, SpellAbility sa, GameEntity affected, String question) { return coin(); }
        @Override public boolean payCostToPreventEffect(Cost cost, SpellAbility sa, boolean paid, FCollectionView<Player> payers) {
            return coin() && super.payCostToPreventEffect(cost, sa, paid, payers);
        }
        @Override public <T extends GameEntity> T chooseSingleEntityForEffect(FCollectionView<T> options, DelayedReveal reveal, SpellAbility sa, String title, boolean optional, Player related, Map<String, Object> params) {
            if (options.isEmpty() || (optional && pick(3) == 0)) return null;
            return options.get(pick(options.size()));
        }
        @Override public <T extends GameEntity> List<T> chooseEntitiesForEffect(FCollectionView<T> options, int min, int max, DelayedReveal reveal, SpellAbility sa, String title, Player related, Map<String, Object> params) {
            return some(options, min, max);
        }
        <T> List<T> some(Iterable<T> from, int min, int max) {
            List<T> list = Lists.newArrayList(from);
            Collections.shuffle(list, rng);
            max = Math.min(max, list.size());
            min = Math.min(min, max);
            return new ArrayList<>(list.subList(0, min + pick(max - min + 1)));
        }
        @Override public CardCollectionView chooseCardsForEffect(CardCollectionView from, SpellAbility sa, String title, int min, int max, boolean optional, Map<String, Object> params) {
            return new CardCollection(some(from, optional ? 0 : min, max));
        }
        @Override public CardCollectionView choosePermanentsToSacrifice(SpellAbility sa, int min, int max, CardCollectionView valid, String message) {
            return new CardCollection(some(valid, min, max));
        }
        @Override public CardCollectionView choosePermanentsToDestroy(SpellAbility sa, int min, int max, CardCollectionView valid, String message) {
            return new CardCollection(some(valid, min, max));
        }
        @Override public CardCollection chooseCardsToDiscardFrom(Player p, SpellAbility sa, CardCollection valid, int min, int max, CardCollectionView visible) {
            return new CardCollection(some(valid, min, max));
        }
        @Override public CardCollectionView chooseCardsToDiscardToMaximumHandSize(int n) {
            return new CardCollection(some(player.getCardsIn(ZoneType.Hand), n, n));
        }
        @Override public Card chooseSingleCardForZoneChange(ZoneType dest, List<ZoneType> origin, SpellAbility sa, CardCollection from, DelayedReveal reveal, String prompt, boolean optional, Player decider) {
            if (from.isEmpty() || (optional && pick(4) == 0)) return null;
            return from.get(pick(from.size()));
        }
        @Override public List<Card> chooseCardsForZoneChange(ZoneType dest, List<ZoneType> origin, SpellAbility sa, CardCollection from, int min, int max, DelayedReveal reveal, String prompt, Player decider) {
            return some(from, min, max);
        }
        @Override public CardCollectionView orderMoveToZoneList(CardCollectionView cards, ZoneType dest, SpellAbility source) {
            List<Card> list = Lists.newArrayList(cards);
            Collections.shuffle(list, rng);
            return new CardCollection(list);
        }
        ImmutablePair<CardCollection, CardCollection> split(CardCollection cards) {
            List<Card> list = Lists.newArrayList(cards);
            Collections.shuffle(list, rng);
            int n = pick(list.size() + 1);
            return ImmutablePair.of(new CardCollection(list.subList(0, n)), new CardCollection(list.subList(n, list.size())));
        }
        @Override public ImmutablePair<CardCollection, CardCollection> arrangeForScry(CardCollection top) { return split(top); }
        @Override public ImmutablePair<CardCollection, CardCollection> arrangeForSurveil(CardCollection top) { return split(top); }
        @Override public boolean willPutCardOnTop(Card c) { return coin(); }
        @Override public SpellAbility chooseSingleSpellForEffect(List<SpellAbility> spells, SpellAbility sa, String title, Map<String, Object> params) {
            return spells.isEmpty() ? null : spells.get(pick(spells.size()));
        }
        @Override public List<AbilitySub> chooseModeForAbility(SpellAbility sa, List<AbilitySub> possible, int min, int num, boolean repeat) {
            List<AbilitySub> legal = new ArrayList<>();
            for (AbilitySub s : possible) {
                boolean ok = true;
                for (SpellAbility part = s; part != null; part = part.getSubAbility()) {
                    part.setActivatingPlayer(player);
                    if (part.usesTargeting() && part.getMinTargets() > 0 && part.getTargetRestrictions().getNumCandidates(part) < part.getMinTargets()) ok = false;
                }
                if (ok) legal.add(s);
            }
            if (legal.isEmpty() || (!repeat && legal.size() < min)) {
                if (sa.isTrigger()) return new ArrayList<>();
                throw new Stop("no legal modes");
            }
            if (sa.getHostCard().hasKeyword(Keyword.ESCALATE)) num = Math.max(min, 1);   // the extra cost isn't paid here
            List<AbilitySub> chosen = new ArrayList<>();
            if (repeat) for (int i = Math.max(min, 1) + pick(num - Math.max(min, 1) + 1); i > 0; --i) chosen.add(legal.get(pick(legal.size())));
            else chosen = some(legal, Math.max(min, 1), num);
            chosen.sort(Comparator.comparingInt(possible::indexOf));   // in the order printed (rule 700.2)
            return chosen;
        }
        @Override public byte chooseColor(String message, SpellAbility sa, ColorSet colors) { return color(colors); }
        @Override public byte chooseColorAllowColorless(String message, Card c, ColorSet colors) { return color(colors); }
        byte color(ColorSet colors) {
            List<Byte> all = new ArrayList<>();
            for (byte c : MagicColor.WUBRG) if (colors.hasAnyColor(c)) all.add(c);
            return all.isEmpty() ? 0 : all.get(pick(all.size()));
        }
        @Override public int chooseNumber(SpellAbility sa, String title, int min, int max) { return min + pick(Math.min(max - min, 6) + 1); }
        @Override public int chooseNumber(SpellAbility sa, String title, int min, int max, Map<String, Object> params) { return min + pick(Math.min(max - min, 6) + 1); }
        @Override public int chooseNumber(SpellAbility sa, String title, List<Integer> values, Player related) { return values.get(pick(values.size())); }
        @Override public Integer announceRequirements(SpellAbility sa, int min, int max, String announce) { return min + pick(Math.min(max - min, 4) + 1); }
        @Override public boolean chooseBinary(SpellAbility sa, String q, BinaryChoiceType kind, Boolean def) { return coin(); }
        @Override public boolean chooseBinary(SpellAbility sa, String q, BinaryChoiceType kind, Map<String, Object> params) { return coin(); }
        @Override public CounterType chooseCounterType(List<CounterType> options, SpellAbility sa, String prompt, Map<String, Object> params) { return options.get(pick(options.size())); }
        @Override public List<OptionalCostValue> chooseOptionalCosts(SpellAbility chosen, List<OptionalCostValue> costs) { return some(costs, 0, costs.size()); }
        // The mana is in the pool: nothing is tapped to help.
        @Override public Map<Card, ManaCostShard> chooseCardsForConvokeOrImprovise(SpellAbility sa, ManaCost cost, CardCollectionView untapped, boolean artifacts, boolean creatures, Integer max) { return new HashMap<>(); }
        @Override public ReplacementEffect chooseSingleReplacementEffect(List<ReplacementEffect> r) { return r.get(pick(r.size())); }
        // A shuffled library is put in alphabetical order, as compare_forge's build of the engine does.
        @Override public CardCollectionView cheatShuffle(CardCollectionView list) {
            List<Card> cards = Lists.newArrayList(list);
            cards.sort(Comparator.comparing(ForgeTraces::front));
            return new CardCollection(cards);
        }

        @Override public void declareAttackers(Player attacker, Combat combat) {
            StringBuilder names = new StringBuilder();
            List<GameEntity> defenders = Lists.newArrayList(combat.getDefenders());
            for (Card c : some(player.getCreaturesInPlay(), 0, 5)) {
                GameEntity d = defenders.get(pick(3) == 0 ? pick(defenders.size()) : 0);
                if (CombatUtil.canAttack(c, d)) combat.addAttacker(c, d);
            }
            if (!CombatUtil.validateAttackers(combat)) throw new Stop("attack not allowed");
            for (Card c : combat.getAttackers()) names.append(shown(c)).append('^');
            run.line("attack " + names);
        }
        @Override public void declareBlockers(Player defender, Combat combat) {
            StringBuilder names = new StringBuilder();
            for (Card b : some(player.getCreaturesInPlay(), 0, 5)) {
                List<Card> can = new ArrayList<>();
                for (Card a : combat.getAttackers()) if (CombatUtil.canBlock(a, b, combat)) can.add(a);
                if (!can.isEmpty()) { Card a = can.get(pick(can.size())); combat.addBlocker(a, b); }
            }
            if (CombatUtil.validateBlocks(combat, defender) != null) throw new Stop("block not allowed");
            for (Card a : combat.getAttackers()) for (Card b : combat.getBlockers(a)) names.append(shown(b)).append('>').append(shown(a)).append('^');
            run.line("block " + names);
        }
    }

    static class Driver {
        static List<SpellAbility> next(Game g, Player p, PhaseType phase) {
            String state = state(g);
            if (run.pending != null) {
                // The action failed before it reached the stack: forget it if nothing changed.
                if (!g.getStack().isEmpty()) throw new Stop("stack");
                if (state.equals(run.before)) run.line("same " + run.pending);
                else run.line(run.pending);
                run.pending = null;
            }
            run.responses = 0;
            run.line("state " + g.getPhaseHandler().getTurn() + " " + g.getPlayers().indexOf(p) + " " + (phase == PhaseType.MAIN1 ? 1 : 2) + " " + state);
            if (run.steps <= 0) throw new Stop("done");
            mana(g, p);
            if (pick(5) == 0) {   // go on to combat, or to the next turn
                if (phase == PhaseType.MAIN2 && --run.turns < 0) throw new Stop("done");
                --run.steps;
                run.line("pass");
                return null;
            }
            SpellAbility sa = choose(g, p);
            if (sa != null) {
                --run.steps;
                run.before = state;
                run.pending = "do " + describe(sa);
                return Lists.newArrayList(sa);
            }
            run.line("pass");
            --run.steps;
            if (phase == PhaseType.MAIN2 && --run.turns < 0) throw new Stop("done");
            return null;
        }
        // An instant or an ability while the other player's spell waits, or in a step without main phase actions.
        static List<SpellAbility> respond(Game g, Player p) {
            fill(p);
            SpellAbility sa = choose(g, p);
            if (sa == null) { p.getManaPool().resetPool(); return null; }
            run.response = sa;
            return Lists.newArrayList(sa);
        }
        static String describe(SpellAbility sa) {
            String kind = sa.isLandAbility() ? "land" : sa.isSpell() ? "cast" : "use";
            return kind + " " + sa.getHostCard().getZone().getZoneType() + " " + (sa.getHostCard().isInPlay() ? shown(sa.getHostCard()) : front(sa.getHostCard())) + " ## " +
                    sa.toString().replace('\n', ' ').replace('\r', ' ');
        }
        static SpellAbility choose(Game g, Player p) {
            List<SpellAbility> all = new ArrayList<>(), options = new ArrayList<>();
            CardCollection hand = new CardCollection(), others = new CardCollection();
            for (Card c : ComputerUtilAbility.getAvailableCards(g, p)) (c.isInZone(ZoneType.Hand) || c.isInPlay() ? hand : others).add(c);
            // Elsewhere the ways to cast a card already include the alternative costs.
            options.addAll(ComputerUtilAbility.getOriginalAndAltCostAbilities(ComputerUtilAbility.getSpellAbilities(hand, p), p));
            options.addAll(ComputerUtilAbility.getSpellAbilities(others, p));
            for (SpellAbility sa : options) {
                sa.setActivatingPlayer(p);
                if (sa.isManaAbility() || !sa.canPlay() || !sa.checkRestrictions(p)) continue;
                if (sa.isLandAbility() && p.getLandsPlayedThisTurn() > 0 && !sa.canPlay()) continue;
                all.add(sa);
            }
            Collections.shuffle(all, rng);
            // Every card gets the same chance, however many abilities it has.
            Map<Card, SpellAbility> byCard = new LinkedHashMap<>();
            for (SpellAbility sa : all) byCard.putIfAbsent(sa.getHostCard(), sa);
            for (SpellAbility sa : byCard.values()) {
                if (sa.getPayCosts() != null && sa.getPayCosts().hasXInAnyCostPart()) sa.setXManaCostPaid(pick(4));
                boolean possible = true;
                if (sa.getApi() != ApiType.Charm)
                    for (SpellAbility part = sa; part != null; part = part.getSubAbility())
                        if (part.usesTargeting() && part.getTargetRestrictions().getNumCandidates(part) < part.getMinTargets()) possible = false;
                if (!possible) continue;
                if (!sa.isLandAbility() && !ComputerUtilCost.canPayCost(sa, p, false)) continue;
                return sa;
            }
            return null;
        }
        static void mana(Game g, Player p) {
            for (Player each : g.getPlayers()) each.getManaPool().resetPool();
            fill(p);
        }
        static void fill(Player p) {
            p.getManaPool().resetPool();
            Card source = p.getCardsIn(ZoneType.Library).isEmpty() ? null : p.getCardsIn(ZoneType.Library).getLast();
            if (source == null) throw new Stop("done");
            List<Mana> all = new ArrayList<>();
            for (byte c : new byte[]{MagicColor.WHITE, MagicColor.BLUE, MagicColor.BLACK, MagicColor.RED, MagicColor.GREEN, (byte) ManaAtom.COLORLESS})
                for (int i = 0; i < 4; ++i) all.add(new Mana(c, source, null, p));
            p.getManaPool().addMana(all);
        }
    }

    static String front(Card c) {
        IPaperCard paper = c.getPaperCard();
        String name = paper != null && !c.isToken() ? paper.getName() : c.getName();
        int cut = name.indexOf(" // ");
        return cut < 0 ? name : name.substring(0, cut);
    }
    static String shown(Card c) {
        if (c.isToken()) return "token";
        return c.isFaceDown() ? "facedown" : c.getName().replaceAll(" Token$", "");   // a card that copies a token
    }

    static final Keyword[] KEYWORDS = {Keyword.FLYING, Keyword.FIRST_STRIKE, Keyword.DOUBLE_STRIKE, Keyword.TRAMPLE, Keyword.VIGILANCE,
        Keyword.DEATHTOUCH, Keyword.LIFELINK, Keyword.HASTE, Keyword.INDESTRUCTIBLE, Keyword.MENACE, Keyword.REACH, Keyword.DEFENDER, Keyword.HEXPROOF};
    static final String[] LETTERS = {"fl", "fs", "ds", "tr", "vi", "de", "li", "ha", "in", "me", "re", "df", "hx"};

    static String names(Iterable<Card> cards) {
        List<String> list = new ArrayList<>();
        for (Card c : cards) list.add(front(c));
        Collections.sort(list);
        return String.join("^", list);
    }
    static String state(Game g) {
        StringBuilder s = new StringBuilder();
        for (Player p : g.getPlayers()) {
            s.append("life=").append(p.getLife()).append(" poison=").append(p.getPoisonCounters());
            s.append(" energy=").append(p.getCounters(CounterEnumType.ENERGY));
            s.append(" ~hand:").append(names(p.getCardsIn(ZoneType.Hand)));
            s.append(" ~grave:").append(names(p.getCardsIn(ZoneType.Graveyard)));
            List<Card> exile = new ArrayList<>();
            for (Card c : p.getCardsIn(ZoneType.Exile))
                if (c.getCurrentStateName() != CardStateName.PreparedSpell) exile.add(c);   // Forge's copy for a prepared creature
            s.append(" ~exile:").append(names(exile));
            StringBuilder lib = new StringBuilder();
            for (Card c : p.getCardsIn(ZoneType.Library)) lib.append(front(c)).append('^');
            s.append(" ~library:").append(lib);
            List<String> field = new ArrayList<>();
            for (Card c : p.getCardsIn(ZoneType.Battlefield)) field.add(permanent(c));
            Collections.sort(field);
            s.append(" ~field:").append(String.join("^", field)).append(" ~~ ");
        }
        return s.toString().trim();
    }
    static String permanent(Card c) {
        StringBuilder s = new StringBuilder(shown(c));
        s.append('|');
        CardTypeView t = c.getType();
        if (t.isLegendary()) s.append('L');
        if (t.isCreature()) s.append('c');
        if (t.isArtifact()) s.append('a');
        if (t.isEnchantment()) s.append('e');
        if (t.isLand()) s.append('l');
        if (t.isPlaneswalker()) s.append('p');
        s.append('|');
        for (byte col : MagicColor.WUBRG) if (c.getColor().hasAnyColor(col)) s.append(MagicColor.toShortString(col));
        s.append('|');
        if (t.isCreature()) s.append(c.getNetPower()).append('/').append(c.getNetToughness()).append(" d").append(c.getDamage());
        s.append('|').append(c.isTapped() ? "T" : "");
        s.append('|');
        TreeMap<String, Integer> counters = new TreeMap<>();
        for (var e : c.getCounters().entrySet()) if (e.getCount() > 0) counters.put(e.getElement().getName().toLowerCase(), e.getCount());
        counters.forEach((k, v) -> s.append(k).append(':').append(v).append(','));
        s.append('|');
        for (int i = 0; i < KEYWORDS.length; ++i) if (c.hasKeyword(KEYWORDS[i])) s.append(LETTERS[i]).append(',');
        s.append('|');
        if (c.getAttachedTo() != null) s.append(shown(c.getAttachedTo()));
        else if (c.getEntityAttachedTo() != null) s.append("player");
        return s.toString();
    }

    static Card make(String name, Player p) {
        IPaperCard paper = FModel.getMagicDb().getCommonCards().getCard(name);
        if (paper == null && name.contains(" // ")) paper = FModel.getMagicDb().getCommonCards().getCard(name.substring(0, name.indexOf(" // ")));
        if (paper == null) throw new RuntimeException("no card " + name);
        Card c = Card.fromPaperCard(paper, p);
        c.setGameTimestamp(p.getGame().getNextTimestamp());
        return c;
    }

    // What they do depends on which mana paid for them, which this comparison leaves to each engine.
    static final Set<String> SKIPPED = Set.of("Together as One", "Pentad Prism", "Batroc the Leaper",
        // Forge leaves out a target or makes an ability optional.
        "Saheeli, Sublime Artificer", "Uro, Titan of Nature's Wrath");
    static final Set<String> notOnField = Set.of("Walking Ballista", "True-Name Nemesis", "Phyrexian Metamorph");

    static void scenario(long seed) {
        rng = new Random(seed);
        MyRandom.setRandom(new Random(seed));
        run = new Run(4 + pick(9), 1 + pick(3));
        List<RegisteredPlayer> players = Lists.newArrayList();
        Deck empty = new Deck();
        players.add(new RegisteredPlayer(empty).setPlayer(new Lobby("p0")));
        players.add(new RegisteredPlayer(empty).setPlayer(new Lobby("p1")));
        GameRules rules = new GameRules(GameType.Constructed);
        Match match = new Match(rules, players, "Compare");
        Game g = new Game(players, rules, match);
        g.setAge(GameStage.Play);
        Player first = g.getPlayers().get(0);
        g.getPhaseHandler().devModeSet(PhaseType.MAIN1, first, 3);
        run.line("scenario " + seed);
        // The cards: no two the same, so a name says which one is meant.
        List<String> deck = new ArrayList<>(pool);
        Collections.shuffle(deck, rng);
        // Each card in turn is in the first player's hand, whatever the others are.
        Collections.swap(deck, deck.indexOf(pool.get((int) (seed % pool.size()))), deck.size() - 1);
        String chosen = deck.remove(deck.size() - 1);
        int at = 0;
        for (int seat = 0; seat < 2; ++seat) {
            Player p = g.getPlayers().get(seat);
            String[] basics = {"Plains", "Island", "Swamp", "Mountain", "Forest"};
            for (int i = 0; i < 2; ++i) place(g, p, seat, ZoneType.Battlefield, basics[pick(5)]);
            int field = 2 + pick(4), hand = 2 + pick(3), grave = pick(3) == 0 ? 6 + pick(4) : pick(4), library = 8;
            if (seat == 0) place(g, p, seat, ZoneType.Hand, chosen);
            for (int i = 0; i < field; ++at) {
                Card c = make(deck.get(at), p);
                CardTypeView t = c.getType();
                if (!c.isPermanent() || c.isAura() || t.hasSubtype("Saga") || notOnField.contains(deck.get(at))) {
                    place(g, p, seat, ZoneType.Library, deck.get(at));
                    continue;
                }
                place(g, p, seat, ZoneType.Battlefield, deck.get(at));
                ++i;
            }
            for (int i = 0; i < hand; ++i) place(g, p, seat, ZoneType.Hand, deck.get(at++));
            for (int i = 0; i < grave; ++i) place(g, p, seat, ZoneType.Graveyard, deck.get(at++));
            for (int i = 0; i < library; ++i) place(g, p, seat, ZoneType.Library, pick(3) == 0 ? basics[pick(5)] : deck.get(at++));
        }
        run.line("begin");
        g.getAction().checkStateEffects(true);
        g.getPhaseHandler().setPriority(first);
        g.getPhaseHandler().onStackResolved();
        g.copyLastState();
        String why = "done";
        try {
            for (int i = 0; i < 2000 && !g.isGameOver(); ++i) g.getPhaseHandler().mainLoopStep();
            if (g.isGameOver()) {
                if (run.pending != null) run.line(run.pending);
                run.line("over " + (g.getOutcome() != null && g.getOutcome().isDraw() ? "draw" : first.hasLost() ? "1" : "0"));
            }
        } catch (Stop e) {
            why = e.getMessage();
        } catch (Throwable e) {
            StackTraceElement[] st = e.getStackTrace();
            why = "forge error " + e + (st.length > 0 ? " at " + st[0] : "") + (st.length > 1 ? " at " + st[1] : "");
        }
        if (why.startsWith("forge error")) run.line("# " + why.replace('\n', ' '));
        run.line("end " + why.replace('\n', ' '));
        out.print(run.text);
    }
    static void place(Game g, Player p, int seat, ZoneType zone, String name) {
        Card c = make(name, p);
        p.getZone(zone).add(c);
        if (zone == ZoneType.Battlefield) {
            c.setSickness(false);
            if (c.getType().isPlaneswalker()) c.setCounters(CounterEnumType.LOYALTY, Integer.parseInt(c.getCurrentState().getBaseLoyalty()));
        }
        run.line("card " + seat + " " + zone + " " + name);
    }

    public static void main(String[] args) throws Exception {
        PrintStream real = System.out;
        System.setOut(new PrintStream(OutputStream.nullOutputStream()));
        if (System.getenv("FORGE_ERRORS") == null) System.setErr(new PrintStream(OutputStream.nullOutputStream()));
        pool = Files.readAllLines(Path.of(args[0]), StandardCharsets.UTF_8).stream().map(String::trim)
            .filter(s -> !s.isEmpty() && !s.startsWith("#") && !SKIPPED.contains(s)).collect(Collectors.toList());
        long first = Long.parseLong(args[1]), count = Long.parseLong(args[2]);
        out = new PrintStream(new BufferedOutputStream(new FileOutputStream(args[3])), false, "UTF-8");
        GuiBase.setInterface(new GuiDesktop());
        FModel.initialize(null, preferences -> {
            preferences.setPref(FPref.LOAD_CARD_SCRIPTS_LAZILY, true);
            preferences.setPref(FPref.UI_LANGUAGE, "en-US");
            return null;
        });
        if (count == 0) {   // check that Forge knows every card
            for (String name : pool) if (FModel.getMagicDb().getCommonCards().getCard(name) == null) {
                StaticData.instance().attemptToLoadCard(name);
                if (FModel.getMagicDb().getCommonCards().getCard(name) == null) real.println("missing " + name);
            }
        }
        long start = System.currentTimeMillis();
        for (long i = 0; i < count; ++i) scenario(first + i);
        out.close();
        real.println(count + " scenarios in " + (System.currentTimeMillis() - start) + " ms");
        System.exit(0);
    }
}
