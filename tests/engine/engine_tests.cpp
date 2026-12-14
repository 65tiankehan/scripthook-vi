// Unit tests of the portable engine (src/engine). No game, no console.
#include "engine/draw.h"
#include "engine/host.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

using namespace shvi::engine;

static int g_failures = 0;
#define CHECK(c)                                                              \
    do {                                                                      \
        if (!(c)) {                                                           \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c);          \
            ++g_failures;                                                     \
        }                                                                     \
    } while (0)

static std::uint64_t g_now = 0;
static std::vector<std::string> g_lines;
static HostConfig Config(NativeBackend* n = nullptr) {
    HostConfig c;
    c.clock = [] { return g_now; };
    c.log = [](const char* l) { g_lines.emplace_back(l); };
    c.natives = n;
    c.ownerOf = [](void* a) { return a; };  // tests use plain addresses as owners
    return c;
}
static bool Logged(const char* text) {
    for (auto& l : g_lines)
        if (l.find(text) != std::string::npos) return true;
    return false;
}

// ---- scheduler
static std::vector<int> g_trace;
static void ScriptA(void*) {
    for (int i = 0; i < 3; ++i) {
        g_trace.push_back(1);
        Scheduler::Wait(0);
    }
}
static void ScriptB(void*) {
    for (;;) {
        g_trace.push_back(2);
        Scheduler::Wait(100);
    }
}
static void Thrower(void*) { throw std::runtime_error("boom"); }

static void TestScheduler() {
    g_now = 0;
    g_trace.clear();
    Scheduler s([] { return g_now; });
    int owner = 0;
    s.Add(&owner, ScriptA, nullptr);
    s.Add(&owner, ScriptB, nullptr);
    CHECK(s.Live() == 2);
    for (int f = 0; f < 5; ++f) {
        s.Tick();
        g_now += 50;
    }
    // A runs frames 0,1,2 then ends at frame 3; B runs at t=0, then every >=100 ms (t=100, 200).
    int a = 0, b = 0;
    for (int v : g_trace) (v == 1 ? a : b)++;
    CHECK(a == 3);
    CHECK(b == 3);
    CHECK(s.Live() == 1);
    CHECK(!Scheduler::InScript());
    s.RemoveOwner(&owner);
    s.Tick();
    CHECK(s.Live() == 0);

    s.Add(&owner, Thrower, nullptr);
    s.Tick();
    CHECK(s.Crashed() == 1);
    CHECK(s.Live() == 0);

    s.Add(&owner, ScriptB, nullptr);
    s.KillAll();
    s.Tick();
    CHECK(s.Live() == 0);
}

// ---- host ABI contract
class CountingNatives final : public NativeBackend {
public:
    int calls = 0;
    std::uint64_t lastHash = 0, ret[4] = {};
    std::vector<std::uint64_t> args;
    void Begin(std::uint64_t h) override { lastHash = h; args.clear(); }
    void Push(std::uint64_t v) override { args.push_back(v); }
    std::uint64_t* Call() override {
        ++calls;
        ret[0] = 42;
        return ret;
    }
    bool Exists(std::uint64_t h) override { return h == shvi_engine_hash("PLAYER_PED_ID"); }
    std::uint64_t HashFromId(std::uint64_t id) override {
        return id == 0x6471F11FF69D8A77ull ? shvi_engine_hash("PLAYER_PED_ID") : 0;
    }
};

static const shvi_api* g_api;
static std::uint64_t g_seen = 0;
static void NativeScript(void*) {
    g_api->native_init(shvi_engine_hash("PLAYER_PED_ID"));
    g_api->native_push64(7);
    g_seen = g_api->native_call()[0];
    for (;;) g_api->script_wait(0);
}
static std::uint64_t AddThree(std::uint64_t a, std::uint64_t b, std::uint64_t c) { return a + b + c; }  // game_call target
static int g_ticks = 0;
static void TickFn(void*) { ++g_ticks; }
static std::vector<std::uint32_t> g_keys;
static void KeyFn(std::uint32_t vk, int down, void*) {
    if (down) g_keys.push_back(vk);
}

static void TestHost() {
    g_lines.clear();
    CountingNatives n;
    Host h(Config(&n));
    g_api = h.Api();
    CHECK(Host::Current() == &h);
    CHECK(shvi_api_compatible(g_api));
    CHECK(g_api->abi_major == SHVI_ABI_MAJOR);
    CHECK(g_api->native_exists(shvi_engine_hash("PLAYER_PED_ID")) == 1);
    CHECK(g_api->native_exists(shvi_engine_hash("NOPE")) == 0);
    // ABI 1.16: a handler id goes through the backend's table; native_exists does not take ids.
    CHECK(SHVI_API_HAS(g_api, native_hash_from_id));
    CHECK(g_api->native_hash_from_id(0x6471F11FF69D8A77ull) == 0x56490000FA92E226ull);
    CHECK(g_api->native_hash_from_id(0x1234) == 0);
    CHECK(g_api->native_exists(0x6471F11FF69D8A77ull) == 0);

    // Outside a script, native_call is refused with zeros and does not reach the backend.
    g_api->native_init(1);
    CHECK(g_api->native_call()[0] == 0);
    CHECK(n.calls == 0);
    CHECK(Logged("refused"));

    int owner = 0;
    CHECK(g_api->script_register(&owner, NativeScript, nullptr) == SHVI_OK);
    CHECK(g_api->tick_register(&owner, TickFn, nullptr) == SHVI_OK);
    CHECK(g_api->keyboard_register(KeyFn, nullptr) == SHVI_OK);
    h.Frame();
    CHECK(g_seen == 42);
    CHECK(n.args.size() == 1 && n.args[0] == 7);
    CHECK(g_ticks == 1);
    h.Key(0x73, true);
    CHECK(g_keys.size() == 1 && g_keys[0] == 0x73);

    // Unsupported surfaces say so instead of crashing.
    CHECK(g_api->world_get_all(SHVI_ENTITY_PED, nullptr, 0) == SHVI_E_UNSUPPORTED);
    CHECK(g_api->present_register(nullptr, nullptr) == SHVI_E_UNSUPPORTED);
    {  // ABI 1.12: no game to create a ped in
        shvi_entity_ref ped{};
        CHECK(SHVI_API_HAS(g_api, ped_create));
        CHECK(g_api->ped_create(0x6B13B6B43F959856ull, 0, 0, 0, 0, 0, &ped) == SHVI_E_UNSUPPORTED);
        CHECK(g_api->ped_create(0x6B13B6B43F959856ull, 0, 0, 0, 0, 0, nullptr) == SHVI_E_INVALID_ARG);
        CHECK(g_api->ped_create(0, 0, 0, 0, 0, 0, &ped) == SHVI_E_INVALID_ARG);
    }
    {  // ABI 1.13: no game image unless the platform gives one
        std::size_t size = 123;
        CHECK(SHVI_API_HAS(g_api, game_image));
        CHECK(g_api->game_image(&size) == nullptr && size == 0);
        CHECK(g_api->game_image(nullptr) == nullptr);
    }
    {  // ABI 1.14: no image to search, no hooks here, and calls only from a callback
        std::uint32_t matches = 9;
        void* original = &matches;
        std::uint64_t ret = 0;
        CHECK(SHVI_API_HAS(g_api, game_unhook));
        CHECK(g_api->game_find("48 8B", &matches) == nullptr && matches == 0);
        CHECK(g_api->game_hook(&owner, &matches, &matches, &original) == SHVI_E_UNSUPPORTED);
        CHECK(g_api->game_unhook(&matches) == SHVI_E_UNSUPPORTED);
        CHECK(g_api->game_call(reinterpret_cast<void*>(&AddThree), 0, nullptr, 0, &ret) == SHVI_E_NOT_READY);
    }
    {  // ABI 1.17: no hook backend here, so no script points
        CHECK(SHVI_API_HAS(g_api, script_point_unregister));
        CHECK(g_api->script_point_register(&owner, shvi_engine_hash("PLAYER_PED_ID"), TickFn, nullptr) ==
              SHVI_E_UNSUPPORTED);
        CHECK(g_api->script_point_unregister(shvi_engine_hash("PLAYER_PED_ID"), TickFn, nullptr) == SHVI_E_UNSUPPORTED);
    }

    // module_unregister removes scripts and callbacks of that owner.
    g_api->module_unregister(&owner);
    h.Frame();
    CHECK(g_ticks == 1);
    CHECK(h.Scripts().Live() == 0);

    // The guard latch stops everything and refuses new registrations.
    CHECK(g_api->script_register(&owner, NativeScript, nullptr) == SHVI_OK);
    h.Block("test");
    CHECK(g_api->is_blocked() == 1);
    CHECK(g_api->script_register(&owner, NativeScript, nullptr) == SHVI_E_BLOCKED);
    h.Frame();
    CHECK(h.Scripts().Live() <= 1);  // reaped on the next scheduler tick
    CHECK(Logged("online guard latched"));
}

// ---- ABI 1.13 game_image
static void TestGameImage() {
    static unsigned char image[64];
    HostConfig cfg;
    cfg.gameImage = [](std::size_t* size) -> void* {
        *size = sizeof(image);
        return image;
    };
    Host h(std::move(cfg));
    const shvi_api* api = h.Api();
    std::size_t size = 0;
    CHECK(api->game_image(&size) == image && size == sizeof(image));
    CHECK(api->game_image(nullptr) == image);
    h.Block("test");  // the guard latch hides it
    size = 1;
    CHECK(api->game_image(&size) == nullptr && size == 0);
}

// ---- ABI 1.15 game_tls
static void TestGameTls() {
    {
        Host h(HostConfig{});  // a platform that gives no way to find the title's TLS
        CHECK(h.Api()->game_tls() == nullptr);
    }
    static unsigned char block[16];
    HostConfig cfg;
    cfg.gameTls = []() -> void* { return block; };
    Host h(std::move(cfg));
    const shvi_api* api = h.Api();
    CHECK(api->game_tls() == block);
    h.Block("test");  // the guard latch hides it
    CHECK(api->game_tls() == nullptr);
}

// ---- ABI 1.14 game_find, game_call
static std::uint64_t g_callResult;
static int g_callStatus = 1, g_heapStatus = 1, g_badArgs = 1, g_tooMany = 1;
static void CallTick(void*) {
    const std::uint64_t args[3] = {40, 1, 1};
    g_callStatus = g_api->game_call(reinterpret_cast<void*>(&AddThree), 0, args, 3, &g_callResult);
    g_heapStatus = g_api->game_call(reinterpret_cast<void*>(&AddThree), SHVI_CALL_SCRIPT_HEAP, args, 3, nullptr);
    g_badArgs = g_api->game_call(nullptr, 0, args, 3, nullptr);
    g_tooMany = g_api->game_call(reinterpret_cast<void*>(&AddThree), 0, args, SHVI_CALL_MAX_ARGS + 1, nullptr);
}
static void TestGameCode() {
    static unsigned char image[64];
    std::memset(image, 0x90, sizeof(image));
    const unsigned char once[] = {0x48, 0x8D, 0x0D, 0x11, 0x22, 0x33, 0x44, 0xE8};
    const unsigned char twice[] = {0x41, 0x56, 0x57};
    std::memcpy(image + 10, once, sizeof(once));
    std::memcpy(image + 30, twice, sizeof(twice));
    std::memcpy(image + 61, twice, sizeof(twice));  // the last bytes of the image count too
    HostConfig cfg;
    cfg.gameImage = [](std::size_t* size) -> void* {
        *size = sizeof(image);
        return image;
    };
    Host h(std::move(cfg));
    g_api = h.Api();
    std::uint32_t matches = 0;
    CHECK(g_api->game_find("48 8D 0D ? ? ? ? E8", &matches) == image + 10 && matches == 1);
    CHECK(g_api->game_find("48 8d 0d ?? ?? ?? ?? e8", nullptr) == image + 10);
    CHECK(g_api->game_find("41 56 57", &matches) == nullptr && matches == 2);   // not unique
    CHECK(g_api->game_find("CC CC", &matches) == nullptr && matches == 0);      // not there
    CHECK(g_api->game_find("? 8D", &matches) == nullptr && matches == 0);       // a wildcard at an end
    CHECK(g_api->game_find("48 8", &matches) == nullptr && matches == 0);       // not a byte
    CHECK(g_api->game_find("", &matches) == nullptr && g_api->game_find(nullptr, &matches) == nullptr);

    int owner = 0;
    CHECK(g_api->tick_register(&owner, CallTick, nullptr) == SHVI_OK);
    h.Frame();
    CHECK(g_callStatus == SHVI_OK && g_callResult == 42);
    CHECK(g_heapStatus == SHVI_E_UNSUPPORTED);  // no script backend with a heap here
    CHECK(g_badArgs == SHVI_E_INVALID_ARG && g_tooMany == SHVI_E_INVALID_ARG);
    h.Block("test");
    CHECK(g_api->game_find("48 8D 0D ? ? ? ? E8", &matches) == nullptr && matches == 0);
}

// ---- ABI 1.12 ped_create
class FakePedScripts final : public ScriptBackend {
public:
    std::uint64_t lastModel = 0;
    int frames_ = 0, framesUntilDone_ = 3;
    bool supported_ = true, ownerReady_ = true, refuse_ = false;  // refuse_: the task finishes with no ped
    int callCount = 0;
    std::uint64_t taskBuf_[7] = {};

    bool SupportsPedCreate() const override { return supported_; }
    int OwnerTick() override { return ownerReady_ ? SHVI_OK : SHVI_E_NOT_READY; }
    int PedCreateStart(std::uint64_t model, float, float, float, float, std::uint64_t* task) override {
        ++callCount;
        if (!supported_) return SHVI_E_UNSUPPORTED;
        if (!ownerReady_) return SHVI_E_NOT_READY;
        lastModel = model;
        frames_ = 0;
        taskBuf_[0] = taskBuf_[1] = 0;
        *task = reinterpret_cast<std::uint64_t>(taskBuf_);
        return SHVI_OK;
    }
    int ReadCreationTask(std::uint64_t task, std::int32_t* status, std::uint64_t ref[2]) override {
        if (!task) return SHVI_E_INVALID_ARG;
        auto* q = reinterpret_cast<std::uint64_t*>(task);
        *status = frames_ >= framesUntilDone_ ? 5 : 3;
        const bool ped = frames_ >= framesUntilDone_ && !refuse_;
        ref[0] = ped ? 0x1234567890ABCDEFull : 0;
        ref[1] = ped ? 0xFEDCBA0987654321ull : 0;
        q[2] = static_cast<std::uint64_t>(*status) << 16;
        q[5] = ref[0];
        q[6] = ref[1];
        return SHVI_OK;
    }
    int PinObject(std::uint64_t, std::uint64_t* pin) override {
        *pin = 1;
        return SHVI_OK;
    }
    int UnpinObject(std::uint64_t) override { return SHVI_OK; }
    int TaskIsCompleted(std::uint64_t, std::int32_t*) override { return SHVI_E_UNSUPPORTED; }
    void Tick() { ++frames_; }
};

class FakePedNatives final : public NativeBackend {
public:
    std::vector<std::string> calls;
    std::uint64_t ret[4] = {};

    void Begin(std::uint64_t hash) override {
        if (hash == shvi_engine_hash("SET_ENTITY_VISIBLE")) calls.push_back("SET_ENTITY_VISIBLE");
    }
    void Push(std::uint64_t) override {}
    std::uint64_t* Call() override { return ret; }
    bool Exists(std::uint64_t hash) override { return hash == shvi_engine_hash("SET_ENTITY_VISIBLE"); }
};

static void TestPedCreate() {
    g_lines.clear();
    FakePedNatives natives;
    FakePedScripts scripts;
    HostConfig cfg = Config(&natives);
    cfg.scripts = &scripts;
    Host h(cfg);
    g_api = h.Api();

    // With no backend support, unsupported.
    scripts.supported_ = false;
    shvi_entity_ref ped{};
    CHECK(g_api->ped_create(0x6B13B6B43F959856ull, 1.0f, 2.0f, 3.0f, 0.5f, 1000, &ped) == SHVI_E_UNSUPPORTED);

    // With support but not in a script fiber, not ready.
    scripts.supported_ = true;
    CHECK(g_api->ped_create(0x6B13B6B43F959856ull, 1.0f, 2.0f, 3.0f, 0.5f, 1000, &ped) == SHVI_E_NOT_READY);

    // Inside a script, it creates and waits.
    int owner = 0;
    static bool runScript = false;
    auto script = [](void*) {
        shvi_entity_ref ped{};
        CHECK(g_api->ped_create(0x6B13B6B43F959856ull, 1.0f, 2.0f, 3.0f, 0.5f, 10000, &ped) == SHVI_OK);
        CHECK(ped.lo == 0x1234567890ABCDEFull);
        CHECK(ped.hi == 0xFEDCBA0987654321ull);
        runScript = true;
        for (;;) g_api->script_wait(0);
    };
    CHECK(g_api->script_register(&owner, script, nullptr) == SHVI_OK);

    // Tick until the ped is created (3 frames).
    for (int i = 0; i < 5; ++i) {
        h.Frame();
        scripts.Tick();
        g_now += 50;
    }
    CHECK(runScript);
    CHECK(natives.calls.size() > 0 && natives.calls[0] == "SET_ENTITY_VISIBLE");
    CHECK(Logged("ped_create:"));
    CHECK(Logged("ok"));
}

static void TestPedCreateFailures() {
    g_lines.clear();
    FakePedScripts scripts;
    HostConfig cfg = Config();
    cfg.scripts = &scripts;
    Host h(cfg);
    g_api = h.Api();
    CHECK(g_api->native_hash_from_id(0x6471F11FF69D8A77ull) == 0);  // no native backend: no table, no ids

    // Task with no reference is a failure.
    int owner = 0;
    scripts.framesUntilDone_ = 1;  // the task finishes with status 5 but no ref
    scripts.refuse_ = true;
    static bool didFail = false;
    auto script = [](void*) {
        shvi_entity_ref ped{};
        int rc = g_api->ped_create(0x6B13B6B43F959856ull, 0, 0, 0, 0, 1000, &ped);
        CHECK(rc == SHVI_E_FAILED);
        CHECK(ped.lo == 0 && ped.hi == 0);
        didFail = true;
        for (;;) g_api->script_wait(0);
    };
    CHECK(g_api->script_register(&owner, script, nullptr) == SHVI_OK);
    for (int i = 0; i < 5; ++i) {
        h.Frame();
        scripts.Tick();
        g_now += 50;
    }
    CHECK(didFail);
    CHECK(Logged("the game refused it"));
}

// ---- shared draw layer (src/engine/draw.h)
static void TestDrawListPublishClear() {
    shvi::draw::DrawList d;
    d.AddRect(0.1f, 0.2f, 0.3f, 0.4f, 0xFF0000FFu);
    d.AddText("hi", 0.5f, 0.5f, 0.4f, 0xFFFFFFFFu, 1);
    CHECK(d.Pending() == 2 && d.Front()->empty());
    auto g = d.Generation();
    d.Publish();
    auto f = d.Front();
    CHECK(f->size() == 2 && d.Pending() == 0 && d.Generation() == g + 1);
    CHECK((*f)[0].kind == shvi::draw::Item::Kind::Rect && (*f)[0].h == 0.4f && (*f)[0].rgba == 0xFF0000FFu);
    CHECK((*f)[1].kind == shvi::draw::Item::Kind::Text && (*f)[1].text == "hi" && (*f)[1].align == 1);
    d.AddRect(0, 0, 1, 1, 0);
    d.Clear();
    CHECK(d.Front()->empty() && d.Pending() == 0);
    CHECK(f->size() == 2);  // a frame a consumer still holds stays intact
}

static void TestDrawTextClamps() {
    shvi::draw::DrawList d;
    d.AddText("a", 0, 0, 0.3f, 0, -1, -5);
    d.AddText("b", 0, 0, 0.3f, 0, 7, 99);
    d.AddText("c", 0, 0, 0.3f, 0, 2, shvi::draw::kFontDisplay);
    d.Publish();
    auto f = d.Front();
    CHECK((*f)[0].align == 0 && (*f)[0].font == shvi::draw::kFontRegular);
    CHECK((*f)[1].align == 2 && (*f)[1].font == shvi::draw::kFontRegular);
    CHECK((*f)[2].align == 2 && (*f)[2].font == shvi::draw::kFontDisplay);
}

static void TestDrawUiEntryPoints() {
    auto& d = shvi::draw::List();
    d.Clear();
    shvi::draw::Rect(0.25f, 0.1f, 0.5f, 0.2f, 0x112233FFu);
    shvi::draw::Text(nullptr, 0.1f, 0.1f, 0.35f, 0, 0xFFFFFFFFu, 0);  // ignored
    char s[] = "MENU";
    shvi::draw::Text(s, 0.5f, 0.12f, 0.4f, shvi::draw::kFontBold, 0xFFFFFFFFu, 1);
    s[0] = 'X';  // the text was copied
    shvi::draw::FinishTick(true);
    auto f = d.Front();
    CHECK(f->size() == 2 && (*f)[1].text == "MENU" && (*f)[1].font == shvi::draw::kFontBold && (*f)[1].scale == 0.4f);
    shvi::draw::FinishTick(false);
    CHECK(d.Front()->empty());
}

static void TestDrawPlatform() {
    struct Counter final : shvi::draw::Platform {
        int n = 0;
        void DisableMenuControls() override { ++n; }
    } c;
    shvi::draw::SetPlatform(nullptr);
    shvi::draw::DisableMenuControls();  // no platform: no-op
    shvi::draw::SetPlatform(&c);
    shvi::draw::DisableMenuControls();
    shvi::draw::DisableMenuControls();
    CHECK(c.n == 2);
    shvi::draw::SetPlatform(nullptr);
}

// ---- ABI 1.14 game_hook through a platform hook backend (the PS5 runtime gives one)
struct FakeHooks final : HookBackend {
    struct Op { char kind; void* target; };
    std::vector<Op> ops;
    std::vector<void*> live;  // what is patched now
    int hookRc = SHVI_OK, unhookRc = SHVI_OK;
    unsigned char tramp[16] = {};
    void** expectOriginal = nullptr;  // the plugin's own pointer must reach the backend
    int Hook(void* target, void* detour, void** original) override {
        ops.push_back({'h', target});
        CHECK(detour != nullptr && original != nullptr);
        if (expectOriginal) CHECK(original == expectOriginal);
        *original = tramp;  // a backend sets it before patching; on failure the host clears it again
        if (hookRc != SHVI_OK) return hookRc;
        live.push_back(target);
        return SHVI_OK;
    }
    int Unhook(void* target) override {
        ops.push_back({'u', target});
        if (unhookRc != SHVI_OK) return unhookRc;
        live.erase(std::remove(live.begin(), live.end(), target), live.end());
        return SHVI_OK;
    }
    bool Live(void* t) const { return std::find(live.begin(), live.end(), t) != live.end(); }
};

static void TestGameHook() {
    g_lines.clear();
    FakeHooks fake;
    unsigned char code[4] = {};  // four distinct "game functions"
    void* const a = &code[0];
    void* const b = &code[1];
    void* const c = &code[2];
    void* const d = &code[3];
    int detour = 0, ownerA = 0, ownerB = 0;
    void* const det = &detour;
    {
        HostConfig cfg = Config();
        cfg.hooks = &fake;
        Host h(cfg);
        const shvi_api* api = h.Api();
        void* original = &ownerA;

        // Arguments are checked before the backend is asked.
        CHECK(api->game_hook(&ownerA, nullptr, det, &original) == SHVI_E_INVALID_ARG);
        CHECK(api->game_hook(&ownerA, a, nullptr, &original) == SHVI_E_INVALID_ARG);
        CHECK(api->game_hook(&ownerA, a, det, nullptr) == SHVI_E_INVALID_ARG);
        CHECK(api->game_unhook(nullptr) == SHVI_E_INVALID_ARG);
        CHECK(fake.ops.empty());

        // A hook: the backend writes the plugin's original itself (before patching), here its trampoline.
        fake.expectOriginal = &original;
        CHECK(api->game_hook(&ownerA, a, det, &original) == SHVI_OK);
        CHECK(original == fake.tramp && fake.Live(a));
        // One hook per target: a second is FAILED without asking the backend.
        original = &ownerA;
        CHECK(api->game_hook(&ownerB, a, det, &original) == SHVI_E_FAILED);
        CHECK(original == nullptr && fake.ops.size() == 1);
        CHECK(Logged("already hooked"));

        // A backend refusal passes through and records nothing.
        fake.hookRc = SHVI_E_FAILED;
        original = &ownerA;
        CHECK(api->game_hook(&ownerA, b, det, &original) == SHVI_E_FAILED && original == nullptr);
        fake.hookRc = SHVI_E_UNSUPPORTED;  // e.g. the PS5 helper is gone
        CHECK(api->game_hook(&ownerA, b, det, &original) == SHVI_E_UNSUPPORTED && original == nullptr);
        fake.hookRc = SHVI_OK;
        const std::size_t asked = fake.ops.size();
        CHECK(api->game_unhook(b) == SHVI_E_INVALID_ARG);  // never hooked: the backend is not asked
        CHECK(fake.ops.size() == asked);

        // game_unhook, and a target can be hooked again after it.
        CHECK(api->game_unhook(a) == SHVI_OK && !fake.Live(a));
        CHECK(api->game_unhook(a) == SHVI_E_INVALID_ARG);
        CHECK(api->game_hook(&ownerA, a, det, &original) == SHVI_OK && fake.Live(a));
        // An unhook the backend cannot do leaves the hook, so it can be tried again.
        fake.unhookRc = SHVI_E_FAILED;
        CHECK(api->game_unhook(a) == SHVI_E_FAILED && fake.Live(a));
        fake.unhookRc = SHVI_OK;
        CHECK(api->game_unhook(a) == SHVI_OK && !fake.Live(a));

        // module_unregister removes that plugin's hooks, newest first, and leaves the others.
        CHECK(api->game_hook(&ownerA, a, det, &original) == SHVI_OK);
        CHECK(api->game_hook(&ownerB, b, det, &original) == SHVI_OK);
        CHECK(api->game_hook(&ownerA, c, det, &original) == SHVI_OK);
        fake.ops.clear();
        api->module_unregister(&ownerA);
        CHECK(fake.ops.size() == 2 && fake.ops[0].kind == 'u' && fake.ops[0].target == c && fake.ops[1].target == a);
        CHECK(!fake.Live(a) && fake.Live(b) && !fake.Live(c));
        CHECK(api->game_unhook(a) == SHVI_E_INVALID_ARG);  // gone from the host's list too

        // A plugin that hooks while it loads owns the hook through the loading owner, whatever it passes.
        h.SetLoadingOwner(&ownerA);
        CHECK(api->game_hook(nullptr, d, det, &original) == SHVI_OK);
        h.SetLoadingOwner(nullptr);
        h.RemoveOwner(&ownerA);
        CHECK(!fake.Live(d) && fake.Live(b));

        // A failed unhook while its owner goes is logged and the entry dropped.
        CHECK(api->game_hook(&ownerA, c, det, &original) == SHVI_OK);
        fake.unhookRc = SHVI_E_FAILED;
        h.RemoveOwner(&ownerA);
        fake.unhookRc = SHVI_OK;
        CHECK(Logged("owner going"));
        CHECK(api->game_unhook(c) == SHVI_E_INVALID_ARG);
        fake.live.erase(std::remove(fake.live.begin(), fake.live.end(), c), fake.live.end());

        // After the online guard latches no new hook goes in; removing one still works.
        CHECK(api->game_hook(&ownerA, a, det, &original) == SHVI_OK);
        h.Block("test");
        original = &ownerA;
        CHECK(api->game_hook(&ownerA, d, det, &original) == SHVI_E_BLOCKED && original == nullptr);
        CHECK(api->game_unhook(a) == SHVI_OK && !fake.Live(a));
        CHECK(fake.Live(b));
    }
    // The host going removes every hook left.
    CHECK(fake.live.empty());
}

// ---- ABI 1.17 script points: callbacks right after a game script's call to a native's handler
static std::vector<std::string> g_seq;  // what ran, in order
static void GameNotice(void*) { g_seq.push_back("game"); }  // the game's handler of the point native
static void GameOther(void*) { g_seq.push_back("other"); }
static const std::uint64_t kNotice = shvi_engine_hash("VI_NOTIFY_SCRIPT_FIELD_CHANGED");
static const std::uint64_t kOther = shvi_engine_hash("OTHER_NATIVE");

struct HandlerNatives final : NativeBackend {
    std::uint64_t ret[4] = {};
    void Begin(std::uint64_t) override {}
    void Push(std::uint64_t) override {}
    std::uint64_t* Call() override { return ret; }
    bool Exists(std::uint64_t h) override { return Handler(h) != nullptr; }
    void* Handler(std::uint64_t h) override {
        return h == kNotice ? reinterpret_cast<void*>(&GameNotice) : h == kOther ? reinterpret_cast<void*>(&GameOther) : nullptr;
    }
};
// Patches by remembering the detour; a "game script" calls a handler through Call, as the patched code would.
struct PatchHooks final : HookBackend {
    std::vector<std::pair<void*, void*>> live;  // target, detour
    int hookRc = SHVI_OK;
    int Hook(void* target, void* detour, void** original) override {
        *original = target;  // the game's own code: here the handler itself
        if (hookRc != SHVI_OK) return hookRc;
        live.emplace_back(target, detour);
        return SHVI_OK;
    }
    int Unhook(void* target) override {
        live.erase(std::remove_if(live.begin(), live.end(), [target](auto& e) { return e.first == target; }), live.end());
        return SHVI_OK;
    }
    bool Live(void* t) const {
        return std::any_of(live.begin(), live.end(), [t](auto& e) { return e.first == t; });
    }
    void Call(void (*handler)(void*)) {
        for (auto& e : live)
            if (e.first == reinterpret_cast<void*>(handler)) return reinterpret_cast<void (*)(void*)>(e.second)(nullptr);
        handler(nullptr);
    }
};
static PatchHooks* g_patch = nullptr;
static Host* g_pointHost = nullptr;
static int g_pointCall = 1, g_pointFrames = 0;
static void PointA(void* user) {
    g_seq.push_back(user ? static_cast<const char*>(user) : "A");
    const std::uint64_t args[3] = {1, 2, 3};
    g_pointCall = g_api->game_call(reinterpret_cast<void*>(&AddThree), 0, args, 3, nullptr);  // allowed here
    g_api->script_wait(100);  // not a fiber: does nothing
}
static void PointNested(void*) {
    g_seq.push_back("nested");
    g_patch->Call(&GameNotice);  // the plugin's own call: the game's handler runs, no callback again
    g_pointHost->Frame();        // the tick never runs inside a script point
}
static void PointThrows(void*) {
    g_seq.push_back("throws");
    throw std::runtime_error("boom");
}
static void PointTick(void*) {
    ++g_pointFrames;
    g_patch->Call(&GameNotice);  // a tick's call is the plugin's: no script points
}

static void TestScriptPoints() {
    g_lines.clear();
    g_seq.clear();
    HandlerNatives natives;
    PatchHooks patch;
    g_patch = &patch;
    int ownerA = 0, ownerB = 0;
    char second[] = "A2";
    {
        HostConfig cfg = Config(&natives);
        cfg.hooks = &patch;
        Host h(cfg);
        g_pointHost = &h;
        g_api = h.Api();
        const shvi_api* api = g_api;

        CHECK(api->script_point_register(&ownerA, kNotice, nullptr, nullptr) == SHVI_E_INVALID_ARG);
        CHECK(api->script_point_register(&ownerA, shvi_engine_hash("NOT_A_SCRIPT_NATIVE"), PointA, nullptr) ==
              SHVI_E_UNSUPPORTED);
        CHECK(patch.live.empty());

        // Before any point: a game call runs the handler only.
        patch.Call(&GameNotice);
        CHECK(g_seq == std::vector<std::string>{"game"});

        // A point runs right after the game's handler, with game_call allowed.
        CHECK(api->script_point_register(&ownerA, kNotice, PointA, nullptr) == SHVI_OK);
        CHECK(patch.Live(reinterpret_cast<void*>(&GameNotice)));
        CHECK(api->script_point_register(&ownerA, kNotice, PointA, nullptr) == SHVI_E_INVALID_ARG);  // same fn and user
        CHECK(api->script_point_register(&ownerB, kNotice, PointA, second) == SHVI_OK);  // another user: another point
        g_seq.clear();
        patch.Call(&GameNotice);
        CHECK((g_seq == std::vector<std::string>{"game", "A", "A2"}));
        CHECK(g_pointCall == SHVI_OK);
        // game_call outside any callback is still refused.
        CHECK(api->game_call(reinterpret_cast<void*>(&AddThree), 0, nullptr, 0, nullptr) == SHVI_E_NOT_READY);

        // The handler has a script point: game_hook on it is refused.
        void* original = nullptr;
        int det = 0;
        CHECK(api->game_hook(&ownerA, reinterpret_cast<void*>(&GameNotice), &det, &original) == SHVI_E_FAILED);

        // Calls the plugin makes from a tick do not reach a script point.
        CHECK(api->tick_register(&ownerA, PointTick, nullptr) == SHVI_OK);
        g_seq.clear();
        h.Frame();
        CHECK(g_pointFrames == 1 && (g_seq == std::vector<std::string>{"game"}));

        // Inside a point: the plugin's own call to the same native, and a frame, run no plugin code.
        CHECK(api->script_point_register(&ownerA, kOther, PointNested, nullptr) == SHVI_OK);
        g_seq.clear();
        patch.Call(&GameOther);
        CHECK((g_seq == std::vector<std::string>{"other", "nested", "game"}));
        CHECK(g_pointFrames == 1);

        // unregister; the handler goes back to the game when its last point goes.
        CHECK(api->script_point_unregister(kOther, PointNested, nullptr) == SHVI_OK);
        CHECK(api->script_point_unregister(kOther, PointNested, nullptr) == SHVI_E_INVALID_ARG);
        CHECK(!patch.Live(reinterpret_cast<void*>(&GameOther)));
        CHECK(api->script_point_unregister(kOther, nullptr, nullptr) == SHVI_E_INVALID_ARG);

        // module_unregister removes that plugin's points and leaves the others.
        api->module_unregister(&ownerA);
        g_seq.clear();
        patch.Call(&GameNotice);
        CHECK((g_seq == std::vector<std::string>{"game", "A2"}));

        // A callback that throws is unregistered and logged; the others still run.
        CHECK(api->script_point_register(&ownerB, kNotice, PointThrows, nullptr) == SHVI_OK);
        g_seq.clear();
        patch.Call(&GameNotice);
        CHECK((g_seq == std::vector<std::string>{"game", "A2", "throws"}));
        CHECK(Logged("threw: unregistered"));
        g_seq.clear();
        patch.Call(&GameNotice);
        CHECK((g_seq == std::vector<std::string>{"game", "A2"}));

        // A handler with a game_hook cannot take a script point; a hook the backend refuses registers nothing.
        api->module_unregister(&ownerB);
        CHECK(!patch.Live(reinterpret_cast<void*>(&GameNotice)));
        CHECK(api->game_hook(&ownerA, reinterpret_cast<void*>(&GameOther), &det, &original) == SHVI_OK);
        CHECK(api->script_point_register(&ownerB, kOther, PointA, nullptr) == SHVI_E_FAILED);
        CHECK(api->game_unhook(reinterpret_cast<void*>(&GameOther)) == SHVI_OK);
        patch.hookRc = SHVI_E_FAILED;
        CHECK(api->script_point_register(&ownerB, kNotice, PointA, nullptr) == SHVI_E_FAILED);
        patch.hookRc = SHVI_OK;
        g_seq.clear();
        patch.Call(&GameNotice);
        CHECK((g_seq == std::vector<std::string>{"game"}));

        // After the online guard latches no point runs and none can be added.
        CHECK(api->script_point_register(&ownerB, kNotice, PointA, nullptr) == SHVI_OK);
        h.Block("test");
        g_seq.clear();
        patch.Call(&GameNotice);
        CHECK((g_seq == std::vector<std::string>{"game"}));
        CHECK(api->script_point_register(&ownerB, kOther, PointA, nullptr) == SHVI_E_BLOCKED);
        CHECK(patch.Live(reinterpret_cast<void*>(&GameNotice)));
    }
    // The host going unhooks every handler.
    CHECK(patch.live.empty());
    g_patch = nullptr;
    g_pointHost = nullptr;
}

// ---- ABI 1.18 ui_texture_*
struct FakeTextures final : shvi::uitex::Backend {
    struct Sent {
        std::uint64_t key;
        std::string name;
        const std::uint8_t* data;
        std::vector<std::uint8_t> bytes;  // what the data pointed at when it was sent
    };
    std::vector<std::uint64_t> taken;  // keys the "game" has
    std::vector<Sent> sent;
    std::vector<shvi::uitex::Progress> progress;  // by slot
    std::vector<bool> reads;                      // by slot
    std::vector<int> cancelled;
    std::vector<std::uint32_t> kept, dropped;
    int submitStatus = SHVI_OK;

    bool Exists(std::uint64_t key) override { return std::find(taken.begin(), taken.end(), key) != taken.end(); }
    int Submit(std::uint64_t key, std::string_view name, const std::uint8_t* data, std::size_t size,
               int* slot) override {
        if (submitStatus != SHVI_OK) return submitStatus;
        sent.push_back({key, std::string(name), data, std::vector<std::uint8_t>(data, data + size)});
        progress.push_back(shvi::uitex::Progress::Pending);
        reads.push_back(true);
        *slot = static_cast<int>(sent.size() - 1);
        return SHVI_OK;
    }
    shvi::uitex::Progress Check(int slot) override { return progress[slot]; }
    bool Keep(int slot, std::uint32_t* handle) override {
        *handle = 0x1000u + static_cast<std::uint32_t>(slot);
        kept.push_back(*handle);
        return true;
    }
    void Cancel(int slot) override { cancelled.push_back(slot); }
    bool Reads(int slot, const std::uint8_t*) override { return reads[slot]; }
    void Drop(std::uint32_t handle) override { dropped.push_back(handle); }
    bool Dropped(std::uint32_t h) const { return std::find(dropped.begin(), dropped.end(), h) != dropped.end(); }
};

static void TestUiTextures() {
    static const std::uint8_t kPng[32] = {0x89, 'P', 'N', 'G', 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
                                          13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28};
    int ownerA = 0, ownerB = 0;
    std::uint64_t key = 1;
    {
        Host h(Config());  // a platform with no way to load pictures
        CHECK(h.Api()->ui_texture_add(&ownerA, "fb_icon", kPng, sizeof kPng, &key) == SHVI_E_UNSUPPORTED && key == 0);
        CHECK(h.Api()->ui_texture_status("fb_icon") == SHVI_E_UNSUPPORTED);
        CHECK(h.Api()->ui_texture_remove("fb_icon") == SHVI_E_UNSUPPORTED);
    }
    // The dictionary key is the game's: these two were read back from the game's own hash (xbox-1.0.2.1).
    CHECK(shvi::uitex::DictionaryKey("shvi_uitex_png") == 0x87410E341CF01324ull);
    CHECK(shvi::uitex::DictionaryKey("shvi_uitex_dds_longer_name") == 0x08EEC8DBABDA1954ull);

    g_lines.clear();
    g_now = 1000;
    FakeTextures fake;
    HostConfig cfg = Config();
    cfg.uiTextures = &fake;
    Host h(cfg);
    const shvi_api* api = h.Api();

    // Arguments are checked before anything is queued.
    const std::string longName(64, 'a');
    CHECK(api->ui_texture_add(&ownerA, nullptr, kPng, sizeof kPng, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_add(&ownerA, "", kPng, sizeof kPng, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_add(&ownerA, "Fb_icon", kPng, sizeof kPng, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_add(&ownerA, "fb-icon", kPng, sizeof kPng, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_add(&ownerA, longName.c_str(), kPng, sizeof kPng, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_add(&ownerA, longName.c_str() + 1, kPng, sizeof kPng, &key) == SHVI_OK);  // 63 bytes
    CHECK(api->ui_texture_remove(longName.c_str() + 1) == SHVI_OK);
    CHECK(api->ui_texture_add(&ownerA, "fb_icon", nullptr, sizeof kPng, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_add(&ownerA, "fb_icon", kPng, 15, &key) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_status("fb_icon") == SHVI_E_INVALID_ARG);
    h.Frame();
    CHECK(fake.sent.empty());

    // Added: the host keeps its own copy, so the plugin's buffer can go at once.
    std::vector<std::uint8_t> mine(kPng, kPng + sizeof kPng);
    CHECK(api->ui_texture_add(&ownerA, "shvi_uitex_png", mine.data(), static_cast<std::uint32_t>(mine.size()),
                              &key) == SHVI_OK);
    CHECK(key == 0x87410E341CF01324ull);
    CHECK(api->ui_texture_add(&ownerB, "shvi_uitex_png", kPng, sizeof kPng, nullptr) == SHVI_E_INVALID_ARG);  // in use
    std::fill(mine.begin(), mine.end(), std::uint8_t{0});
    CHECK(api->ui_texture_status("shvi_uitex_png") == SHVI_E_NOT_READY);
    h.Frame();
    CHECK(fake.sent.size() == 1 && fake.sent[0].key == key && fake.sent[0].name == "shvi_uitex_png");
    CHECK(fake.sent[0].bytes == std::vector<std::uint8_t>(kPng, kPng + sizeof kPng));
    CHECK(api->ui_texture_status("shvi_uitex_png") == SHVI_E_NOT_READY);
    h.Frame();
    CHECK(fake.sent.size() == 1);  // submitted once
    fake.progress[0] = shvi::uitex::Progress::Ready;
    h.Frame();
    CHECK(fake.kept.size() == 1 && api->ui_texture_status("shvi_uitex_png") == SHVI_OK);
    CHECK(Logged("shvi_uitex_png is in the game's textures"));
    // The copy stays while the game may still read it, then goes.
    CHECK(h.uiTexturesForTest().StaleCount() == 1);
    h.Frame();
    CHECK(h.uiTexturesForTest().StaleCount() == 1);
    fake.reads[0] = false;
    h.Frame();
    CHECK(h.uiTexturesForTest().StaleCount() == 0);

    // Removed: the game lets go at the next frame. The name is free at once.
    CHECK(api->ui_texture_remove("shvi_uitex_png") == SHVI_OK);
    CHECK(api->ui_texture_status("shvi_uitex_png") == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_remove("shvi_uitex_png") == SHVI_E_INVALID_ARG);
    CHECK(fake.dropped.empty());
    // Added again in the same frame (a hot reload): the old one is let go first, the new one waits for the game
    // to free the dictionary, then goes.
    CHECK(api->ui_texture_add(&ownerA, "shvi_uitex_png", kPng, sizeof kPng, nullptr) == SHVI_OK);
    fake.taken.push_back(key);
    h.Frame();
    CHECK(fake.Dropped(0x1000) && fake.sent.size() == 1);
    fake.taken.clear();
    h.Frame();
    CHECK(fake.sent.size() == 2 && fake.sent[1].name == "shvi_uitex_png");
    fake.progress[1] = shvi::uitex::Progress::Ready;
    h.Frame();
    CHECK(api->ui_texture_status("shvi_uitex_png") == SHVI_OK);

    // A name the game has and keeps: FAILED after 10 s, without asking the game to decode anything.
    const std::uint64_t taken = shvi::uitex::DictionaryKey("game_owned");
    fake.taken.push_back(taken);
    CHECK(api->ui_texture_add(&ownerA, "game_owned", kPng, sizeof kPng, nullptr) == SHVI_OK);
    h.Frame();
    g_now += 9000;
    h.Frame();
    CHECK(api->ui_texture_status("game_owned") == SHVI_E_NOT_READY);
    g_now += 2000;
    h.Frame();
    CHECK(api->ui_texture_status("game_owned") == SHVI_E_FAILED && Logged("game_owned not shown"));
    CHECK(fake.sent.size() == 2);
    CHECK(api->ui_texture_remove("game_owned") == SHVI_OK);

    // A file the game cannot decode: the request is given back, FAILED.
    CHECK(api->ui_texture_add(&ownerA, "broken", kPng, sizeof kPng, nullptr) == SHVI_OK);
    h.Frame();
    const int brokenSlot = static_cast<int>(fake.sent.size() - 1);
    fake.progress[brokenSlot] = shvi::uitex::Progress::Failed;
    h.Frame();
    CHECK(api->ui_texture_status("broken") == SHVI_E_FAILED);
    CHECK(std::find(fake.cancelled.begin(), fake.cancelled.end(), brokenSlot) != fake.cancelled.end());
    CHECK(api->ui_texture_remove("broken") == SHVI_OK);

    // No free request in the game: it waits and goes once there is one.
    fake.submitStatus = SHVI_E_NOT_READY;
    CHECK(api->ui_texture_add(&ownerA, "later", kPng, sizeof kPng, nullptr) == SHVI_OK);
    const std::size_t before = fake.sent.size();
    h.Frame();
    h.Frame();
    CHECK(fake.sent.size() == before && api->ui_texture_status("later") == SHVI_E_NOT_READY);
    fake.submitStatus = SHVI_OK;
    h.Frame();
    CHECK(fake.sent.size() == before + 1);
    CHECK(api->ui_texture_remove("later") == SHVI_OK);
    h.Frame();  // decoding when removed: the request is given back
    CHECK(fake.cancelled.back() == static_cast<int>(before));

    // At most a few decode at once: the game's own pictures share its requests.
    const char* many[] = {"m0", "m1", "m2", "m3", "m4", "m5"};
    for (const char* n : many) CHECK(api->ui_texture_add(&ownerB, n, kPng, sizeof kPng, nullptr) == SHVI_OK);
    const std::size_t first = fake.sent.size();
    h.Frame();
    CHECK(fake.sent.size() == first + shvi::uitex::kMaxDecoding);
    fake.progress[first] = shvi::uitex::Progress::Ready;
    h.Frame();
    CHECK(fake.sent.size() == first + shvi::uitex::kMaxDecoding + 1);

    // The plugin goes: its shown pictures are let go, its pending ones given back, other plugins' stay.
    CHECK(api->ui_texture_add(&ownerA, "a_keeps", kPng, sizeof kPng, nullptr) == SHVI_OK);
    api->module_unregister(&ownerB);
    const std::size_t cancelledBefore = fake.cancelled.size();
    h.Frame();
    CHECK(fake.Dropped(0x1000u + static_cast<std::uint32_t>(first)));
    CHECK(fake.cancelled.size() > cancelledBefore);
    for (const char* n : many) CHECK(api->ui_texture_status(n) == SHVI_E_INVALID_ARG);
    CHECK(api->ui_texture_status("a_keeps") == SHVI_E_NOT_READY);

    // The online guard: nothing more.
    h.Block("test");
    CHECK(api->ui_texture_add(&ownerA, "after", kPng, sizeof kPng, nullptr) == SHVI_E_BLOCKED);
    CHECK(api->ui_texture_status("a_keeps") == SHVI_E_BLOCKED);
}

int main() {
    TestScheduler();
    TestHost();
    TestDrawListPublishClear();
    TestDrawTextClamps();
    TestDrawUiEntryPoints();
    TestDrawPlatform();
    TestPedCreate();
    TestPedCreateFailures();
    TestGameImage();
    TestGameTls();
    TestGameCode();
    TestGameHook();
    TestScriptPoints();
    TestUiTextures();
    if (g_failures) {
        std::printf("%d check(s) failed\n", g_failures);
        return 1;
    }
    std::printf("engine tests passed\n");
    return 0;
}
