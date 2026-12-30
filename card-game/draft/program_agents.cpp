// Agents outside the engine: a program that reads one JSON question a line and writes one JSON answer a line.
//   outside_bot   Claude Code or Codex on a subscription, through helper.mjs
//   api_bot       a model behind an API, through helper.mjs
//   program_bot   your own program: a heuristic in any language, or a trained model
// Each seat has a process of its own, so nothing one seat is told can reach another. The messages are in README.md.
#include "agent.h"

#include <mutex>

#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace draft {
namespace {
#ifdef _WIN32
std::wstring wide(const std::string& s) {
    std::wstring out(static_cast<std::size_t>(MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), static_cast<int>(out.size()));
    return out;
}
// One argument as CommandLineToArgvW reads it back.
std::string quoted(const std::string& s) {
    if (!s.empty() && s.find_first_of(" \t\"") == std::string::npos) return s;
    std::string out = "\"";
    std::size_t slashes = 0;
    for (const char c : s) {
        if (c == '\\') { ++slashes; continue; }
        out.append(c == '"' ? slashes * 2 + 1 : slashes, '\\');
        slashes = 0;
        out += c;
    }
    out.append(slashes * 2, '\\');
    return out + '"';
}
#endif

class child {
public:
    explicit child(const std::vector<std::string>& command) {
#ifdef _WIN32
        static std::mutex starting;   // so that no other child inherits these pipes
        std::lock_guard<std::mutex> lock(starting);
        SECURITY_ATTRIBUTES inherit{sizeof inherit, nullptr, TRUE};
        HANDLE in_read = nullptr, out_write = nullptr;
        if (!CreatePipe(&in_read, &in_, &inherit, 0) || !CreatePipe(&out_, &out_write, &inherit, 0)) throw std::runtime_error("can't make a pipe");
        SetHandleInformation(in_, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(out_, HANDLE_FLAG_INHERIT, 0);
        STARTUPINFOW info{};
        info.cb = sizeof info;
        info.dwFlags = STARTF_USESTDHANDLES;
        info.hStdInput = in_read;
        info.hStdOutput = out_write;
        info.hStdError = GetStdHandle(STD_ERROR_HANDLE);
        std::string line;
        for (const auto& each : command) line += (line.empty() ? "" : " ") + quoted(each);
        auto text = wide(line);
        PROCESS_INFORMATION process{};
        const bool started = CreateProcessW(nullptr, text.data(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &info, &process) != 0;
        CloseHandle(in_read);
        CloseHandle(out_write);
        if (!started) { CloseHandle(in_); CloseHandle(out_); throw std::runtime_error("can't start " + command.front()); }
        CloseHandle(process.hThread);
        process_ = process.hProcess;
#else
        int in[2], out[2];
        if (pipe(in) != 0 || pipe(out) != 0) throw std::runtime_error("can't make a pipe");
        std::signal(SIGPIPE, SIG_IGN);
        pid_ = fork();
        if (pid_ == 0) {
            dup2(in[0], 0); dup2(out[1], 1);
            for (int each : {in[0], in[1], out[0], out[1]}) close(each);
            std::vector<char*> args;
            for (const auto& each : command) args.push_back(const_cast<char*>(each.c_str()));
            args.push_back(nullptr);
            execvp(args[0], args.data());
            _exit(127);
        }
        close(in[0]); close(out[1]);
        in_ = in[1]; out_ = out[0];
        if (pid_ < 0) throw std::runtime_error("can't start " + command.front());
#endif
    }
    child(const child&) = delete;
    child& operator=(const child&) = delete;
    // Closing its input asks it to end; it gets a moment to.
    ~child() {
#ifdef _WIN32
        CloseHandle(in_);
        if (WaitForSingleObject(process_, 3000) != WAIT_OBJECT_0) TerminateProcess(process_, 1);
        CloseHandle(out_);
        CloseHandle(process_);
#else
        close(in_); close(out_);
        for (int i = 0; i < 30; ++i) { if (waitpid(pid_, nullptr, WNOHANG) != 0) return; usleep(100000); }
        kill(pid_, SIGKILL);
        waitpid(pid_, nullptr, 0);
#endif
    }
    bool write_line(std::string line) {
        line += '\n';
        for (std::size_t at = 0; at < line.size();) {
#ifdef _WIN32
            DWORD done = 0;
            if (!WriteFile(in_, line.data() + at, static_cast<DWORD>(line.size() - at), &done, nullptr) || done == 0) return false;
#else
            const auto done = write(in_, line.data() + at, line.size() - at);
            if (done <= 0) return false;
#endif
            at += static_cast<std::size_t>(done);
        }
        return true;
    }
    std::optional<std::string> read_line() {
        while (true) {
            if (const auto end = buffer_.find('\n'); end != std::string::npos) {
                auto line = buffer_.substr(0, end);
                buffer_.erase(0, end + 1);
                return line;
            }
            char block[65536];
#ifdef _WIN32
            DWORD got = 0;
            if (!ReadFile(out_, block, sizeof block, &got, nullptr) || got == 0) return std::nullopt;
#else
            const auto got = read(out_, block, sizeof block);
            if (got <= 0) return std::nullopt;
#endif
            buffer_.append(block, static_cast<std::size_t>(got));
        }
    }
private:
#ifdef _WIN32
    HANDLE in_ = nullptr, out_ = nullptr, process_ = nullptr;
#else
    int in_ = -1, out_ = -1;
    pid_t pid_ = -1;
#endif
    std::string buffer_;
};

class program_bot : public agent {
public:
    program_bot(json settings, std::vector<std::string> command) : settings_(std::move(settings)), command_(std::move(command)) {}

    answer pick(const pick_question& q) override {
        json message = start("pick", q);
        message.set("pack", q.pack).set("pick", q.pick).set("cards", cards(q.cards)).set("pool", cards(q.pool));
        return ask(message);
    }
    answer build(const deck_question& q) override { return ask(start("deck", q).set("pool", cards(q.pool))); }
    answer play_or_draw(const first_question& q) override {
        json message = start("play or draw", q);
        std::map<std::string, int> deck;
        for (const auto& each : q.deck) ++deck[each->card_name];
        json list = json::object();
        for (const auto& [name, count] : deck) list.set(name, count);
        return ask(message.set("match", q.match).set("game", q.game).set("wins", q.wins).set("losses", q.losses).set("opponent", q.opponent).set("why", q.why).set("deck", list));
    }
    answer sideboard(const sideboard_question& q) override {
        json message = start("sideboard", q);
        message.set("match", q.match).set("game", q.game).set("wins", q.wins).set("losses", q.losses).set("last", q.last).set("opponent", q.opponent).set("events", q.events);
        message.set("pool", cards(q.pool)).set("main", q.main).set("basics", std::vector<int>(q.basics.begin(), q.basics.end())).set("companion", q.companion);
        auto a = ask(message);
        if (a.main.empty()) { a.main = q.main; a.basics = q.basics; a.companion = q.companion; }   // no deck: keep it
        return a;
    }
    answer act(const game_question& q) override {
        json message = start("game", q);
        json options = json::array();
        for (const auto& each : *q.options)
            options.push((each.steps.empty() ? json::object().set("kind", each.build ? q.building ? "start_over" : "build" : "part") : action_json(each.main())).set("text", each.text));
        std::map<std::string, int> deck;
        for (const auto& each : q.deck) ++deck[each->card_name];
        json list = json::object();
        for (const auto& [name, count] : deck) list.set(name, count);
        message.set("match", q.match).set("game", q.game).set("wins", q.wins).set("losses", q.losses).set("opponent", q.opponent).set("deck", list);
        message.set("events", q.events).set("state", state_text(*q.view)).set("decision", q.building ? "building" : decision_name(q.view->decision.value_or(decision_kind::finished))).set("options", options);
        if (q.building) message.set("built", q.built);
        if (wants_data()) message.set("view", state_json(*q.view));
        return ask(message);
    }

    bool builds_moves() const override { return true; }

protected:
    virtual bool wants_data() const { return true; }

private:
    json settings_;
    std::vector<std::string> command_;
    std::unique_ptr<child> process_;

    static json cards(const std::vector<card_ref>& from) {
        json out = json::array();
        for (const card& c : from) out.push(json::object().set("name", c.card_name).set("text", card_text(c)).set("mana_value", c.mana_value()).set("type", type_line(c)));
        return out;
    }
    static json start(const char* type, const question& q) {
        json rules = json::object(), recent = json::array();
        rules.set("seats", q.rules.seats).set("packs", q.rules.packs).set("pack_size", q.rules.pack_size).set("deck_size", q.rules.deck_size).set("rounds", q.rules.rounds).set("wins_needed", q.rules.wins_needed);
        for (const auto& each : q.recent) recent.push(json::object().set("when", each.when).set("choice", each.choice).set("thoughts", each.thoughts));
        return json::object().set("type", type).set("key", q.key).set("seat", q.seat).set("rules", rules).set("log", q.log).set("notes", q.notes).set("recent", recent).set("problem", q.problem);
    }
    answer ask(const json& message) {
        if (!process_) {
            process_ = std::make_unique<child>(command_);
            if (!process_->write_line(json::object().set("type", "hello").set("settings", settings_).dump())) fail("it closed its input");
        }
        if (!process_->write_line(message.dump())) fail("it closed its input");
        const auto line = process_->read_line();
        if (!line) fail("it stopped without answering");
        json reply;
        try { reply = json::parse(*line); } catch (const std::exception& error) { fail(std::string("its answer isn't JSON: ") + error.what()); }
        answer a;
        for (const auto& each : reply["calls"].items())
            a.calls.push_back({each["model"].as_text(), each["prompt"].as_text(), each["reply"].as_text(), each["reasoning"].as_text(), each["error"].as_text(),
                               each["input_tokens"].as_int(), each["output_tokens"].as_int(), each["cost"].as_number(), each["seconds"].as_number()});
        if (reply["error"].is_text()) throw agent_unavailable(reply["error"].as_text(), std::move(a.calls));
        a.choice = reply["choice"].as_int(-1);
        for (const auto& each : reply["main"].items()) a.main.push_back(each.as_int(-1));
        for (std::size_t i = 0; i < 5 && i < reply["basics"].items().size(); ++i) a.basics[i] = reply["basics"].items()[i].as_int(-1);
        a.companion = reply["companion"].as_int(-1);
        for (const auto& each : reply["attackers"].items()) a.attackers.push_back(each.as_int(-1));
        for (const auto& each : reply["blocks"].items()) a.blocks.push_back({each["blocker"].as_int(-1), each["attacker"].as_int(-1)});
        a.until = reply["until"].as_text();
        a.thoughts = reply["thoughts"].as_text();
        if (reply["notes"].is_text()) a.notes = reply["notes"].as_text();
        return a;
    }
    [[noreturn]] void fail(const std::string& why) {
        process_.reset();
        throw agent_unavailable("the agent program " + command_.front() + " failed: " + why);
    }
};

class helper_bot : public program_bot {
public:
    explicit helper_bot(const json& settings) : program_bot(settings, {"node", settings["helper"].as_text("helper.mjs")}) {}
protected:
    bool wants_data() const override { return false; }   // models read the text
};
class outside_bot : public helper_bot { using helper_bot::helper_bot; };   // Claude Code or Codex
class api_bot : public helper_bot { using helper_bot::helper_bot; };       // a model behind an API
}

std::unique_ptr<agent> make_program_agent(const json& settings) {
    const auto kind = settings["kind"].as_text();
    if (kind == "claude-code" || kind == "codex") return std::make_unique<outside_bot>(settings);
    if (kind == "api") return std::make_unique<api_bot>(settings);
    std::vector<std::string> command;
    for (const auto& each : settings["command"].items()) command.push_back(each.as_text());
    if (command.empty()) throw std::runtime_error("an agent of kind \"" + kind + "\" needs a \"command\"");
    return std::make_unique<program_bot>(settings, command);
}
}
