#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <wtsapi32.h>
#include <chrono>
#include "model.hpp"
#include "together.hpp"
#include "pacing.hpp"
#include "panel.hpp"
#include "gesture.hpp"
#include "platforms.hpp"
#include "play.hpp"
bool rasterCompanions(int, int, int, DWORD*);
namespace paws {
using namespace std::chrono;
double now() {
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}
void CALLBACK geometryEvent(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
constexpr UINT edgeMessage = WM_APP + 9;
void CALLBACK platformEvent(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD);
struct DesktopPet {
    HINSTANCE instance{};
    HWND host{}, pet{};
    HANDLE timer{}, standardTimer{}, smoothTimer{};
    HICON trayGlyph{}, mainGlyph{};
    HWINEVENTHOOK foreground{};
    HPOWERNOTIFY display{}, powerSource{};
    HWINEVENTHOOK idleWatch{};
    HWND watched{};
    bool pendingWatch{};
    FrameDeadline pacing;
    int source = -1;
    NOTIFYICONDATAW icon{sizeof(NOTIFYICONDATAW)};
    UINT taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    DesktopPet* owner{};
    std::array<std::unique_ptr<DesktopPet>, 4> extras{};
    bool active = true;
    unsigned registeredKey{};
    bool bindKey(unsigned choice) {
        if (registeredKey == choice)
            return true;
        constexpr UINT keys[] = {0, 'P', 'H', 'T'};
        if (choice >= std::size(keys))
            return false;
        if (choice && !RegisterHotKey(host, 100 + choice, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, keys[choice]))
            return false;
        if (registeredKey)
            UnregisterHotKey(host, 100 + registeredKey);
        registeredKey = choice;
        return true;
    }
    HMONITOR monitor{};
    HWND perch{};
    Area desktop{};
    RECT previousEdge{};
    double edgeCheck{};
    HWINEVENTHOOK moveWatch{}, stateWatch{};
    bool pendingEdge{};
    DWORD perchPid{}, perchTid{};
    Flight flight;
    ToyLayer toy;
    double nextLeap{}, flightCheck{}, nextScout{};
    unsigned liveCorrections{}, evasions{};
    void stopWatch() {
        if (moveWatch)
            UnhookWinEvent(moveWatch);
        if (stateWatch)
            UnhookWinEvent(stateWatch);
        moveWatch = stateWatch = nullptr;
    }
    void detach() {
        if (!perch && !flight.target.window)
            return;
        stopWatch();
        perch = nullptr;
        flight = {};
        toy.close();
        cat.area = desktop;
        if ((!cat.airborne() && cat.y < cat.floor()) || cat.pose == Jump)
            cat.begin(Fall);
        cat.bound();
    }
    void mount(const Platform& ledge) {
        stopWatch();
        perch = ledge.window;
        perchPid = ledge.process;
        perchTid = ledge.thread;
        previousEdge = ledge.bounds;
        cat.area = ledge.floor(desktop);
        cat.x = ledge.x;
        if (!cat.airborne())
            cat.y = cat.floor();
        cat.bound();
        constexpr DWORD flags = WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS;
        moveWatch = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr,
                                    platformEvent, perchPid, perchTid, flags);
        stateWatch = SetWinEventHook(EVENT_OBJECT_DESTROY, EVENT_OBJECT_HIDE, nullptr, platformEvent,
                                     perchPid, perchTid, flags);
        edgeCheck = now() + .17;
    }
    void edge(bool attach) {
        if (!cfg.ledges) {
            detach();
            return;
        }
        if (drag || gates.frozen())
            return;
        if (attach) {
            auto found = Search{desktop, cat}.find();
            if (found.window)
                mount(found);
            return;
        }
        if (!perch)
            return;
        Platform p;
        if (!p.read(perch, desktop, cat.n) || p.process != perchPid || p.thread != perchTid) {
            detach();
            return;
        }
        double x =
            std::clamp(cat.x + p.bounds.left - previousEdge.left, double(p.left), double(p.right - cat.n));
        if (!p.exposed(x, cat.n)) {
            detach();
            return;
        }
        auto dy = p.bounds.top - previousEdge.top;
        if (toy.win && !EqualRect(&previousEdge, &p.bounds))
            toy.close();
        cat.x = x;
        previousEdge = p.bounds;
        cat.area = p.floor(desktop);
        cat.y = cat.airborne() ? cat.y + dy : cat.floor();
        cat.bound();
        if (!toy.win && !participating() && !down && !cat.reduced && !cat.pinned &&
            (cat.pose == Walk || cat.pose == Run) && now() >= nextScout) {
            double look = cat.n * (cat.pose == Run ? .56 : .31);
            double probe = cat.x + look * cat.facing;
            if (!p.exposed(probe, cat.n)) {
                cat.scout();
                nextScout = now() + 2.35;
                ++evasions;
            }
        }
    }
    bool leap() {
        if (!cfg.ledges || down || cat.airborne() || cat.reduced || cat.pinned || gates.frozen())
            return false;
        auto found = Search{desktop, cat, perch, true}.find();
        if (!found.window)
            return false;
        stopWatch();
        perch = nullptr;
        toy.close();
        flight.begin(cat, desktop, found);
        flightCheck = 0;
        nextLeap = now() + 22;
        return true;
    }
    void fly(double elapsed) {
        const bool landing = flight.age + elapsed >= flight.duration + Flight::coil;
        if (landing || now() >= flightCheck) {
            const auto dest = flight.target;
            Platform fresh;
            flightCheck = now() + (battery ? .125 : .068);
            if (!cfg.ledges || !fresh.read(dest.window, desktop, cat.n) || !flight.track(cat, fresh) ||
                !flight.target.exposed(flight.target.x, cat.n)) {
                double falling = std::max(0., cat.velocity),
                       vx = std::clamp(flight.targetVX, -1.8 * cat.n, 1.8 * cat.n);
                flight = {};
                cat.begin(Fall);
                cat.velocity = falling;
                cat.airVX = vx * .55;
                return;
            }
            if (std::abs(dest.x - flight.target.x) > .5 || dest.bounds.top != flight.target.bounds.top)
                ++liveCorrections;
        }
        if (!flight.step(cat, elapsed))
            return;
        auto dest = flight.target;
        flight = {};
        mount(dest);
        cat.begin(Land);
    }
    void stopGames() {
        auto& parent = owner ? *owner : *this;
        parent.toy.close();
        for (auto& p : parent.extras)
            if (p)
                p->toy.close();
    }
    void advanceToy(double elapsed) {
        POINT p{LONG(cat.x + cat.n * .5), LONG(cat.area.bottom - cat.n)};
        if (toy.game.type == ToyLaser)
            GetCursorPos(&p);
        if (!toy.game.step(cat, elapsed, p.x, p.y)) {
            toy.close();
            if (!cat.airborne())
                cat.begin(Happy);
        } else if (!toy.present())
            ++errors;
    }
    Cat cat;
    Store store;
    Settings cfg;
    Panel panel;
    Gates gates;
    Renderer renderer;
    bool battery{}, down{}, drag{}, registered{}, menu{}, shown{}, closing{}, ready{};
    POINT grab{}, start{}, lastDrag{};
    Shake shake;
    Flick flick;
    double nextPointerCheck{};
    double pickedAt{}, nextShake{}, heldAt{};
    bool takeShake{}, pressFeedback{};
    int dragThreshold = 3;
    double last{}, checkAt{}, hoverAt{}, presented{};
    std::array<unsigned, 512> intervals{};
    int trayRetries{};
    unsigned wakes{}, updates{}, errors{};
    int failures{};
    bool precisionTried{};
    const wchar_t* t(const wchar_t* en, const wchar_t* ar) const { return tr(cfg.arabic != 0, en, ar); }
    const wchar_t* speciesLabel(int i) const { return Panel::species(i, cfg.arabic != 0); }
    std::wstring menuLabel(int i) const {
        std::wstring label = speciesLabel(i);
        if (*cfg.profiles[i].name) {
            label += L"  ·  ";
            for (auto c : cfg.profiles[i].name) {
                if (!c)
                    break;
                if (c == L'&')
                    label += L'&';
                label += c;
            }
        }
        return label;
    }
    DesktopPet* firstActive() {
        if (active)
            return this;
        for (auto& child : extras)
            if (child)
                return child.get();
        return nullptr;
    }
    void party(bool resize) {
        if (owner)
            return;
        if (duet.active() && (resize || gates.frozen()))
            endDuo();
        panel.animate(gates.frozen() || battery);
        for (int i = 1; i < SpeciesCount; i++) {
            auto& ptr = extras[i - 1];
            if (!(cfg.animals & (1u << i))) {
                if (ptr) {
                    panel.renderer = &renderer;
                    ptr.reset();
                }
                continue;
            }
            if (!ptr) {
                auto p = std::make_unique<DesktopPet>();
                p->owner = this;
                p->instance = instance;
                p->host = host;
                p->cat.species = Species(i);
                p->renderer.atlas.species = i;
                p->renderer.atlas.companions = rasterCompanions;
                p->cfg = cfg;
                p->cat.seed = uint32_t(GetTickCount64() + i * 98317) | 1;
                p->standardTimer = p->timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
                p->pet = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
                                         petClass, speciesLabel(i), WS_POPUP, 0, 0, 64, 64, nullptr, nullptr,
                                         instance, p.get());
                if (!p->timer || !p->pet) {
                    cfg.animals &= ~(1u << i);
                    panel.error = true;
                    continue;
                }
                p->fit(true);
                p->cat.x =
                    p->cat.area.x + (p->cat.area.right - p->cat.area.x - p->cat.n) * (.12 + .18 * i + .15);
                p->cat.facing = (i % 2) ? -1 : 1;
                p->cat.begin((i % 2) ? Walk : Listen);
                p->ready = true;
                ptr = std::move(p);
            }
            auto& child = *ptr;
            child.cfg = cfg;
            child.renderer.companionBudget = (cfg.mode == 0 ? 3u : 4u) * 1024 * 1024;
            child.gates = gates;
            child.battery = battery;
            child.last = now();
            child.cat.reduced = cfg.reduce != 0;
            child.cat.pinned = cfg.pin != 0;
            child.cat.speed = cfg.speed(i);
            if (cfg.explore && child.nextLeap == 0)
                child.nextLeap = now() + 7 + child.cat.random() * 11;
            if ((child.cat.pinned || child.cat.reduced) && (child.cat.pose == Walk || child.cat.pose == Run))
                child.cat.begin(Sit);
            auto ex = GetWindowLongW(child.pet, GWL_EXSTYLE);
            SetWindowLongW(child.pet, GWL_EXSTYLE,
                           cfg.pass ? ex | WS_EX_TRANSPARENT : ex & ~WS_EX_TRANSPARENT);
            if (resize)
                child.fit();
            child.gates.fullscreen = child.full();
            child.sync(resize);
        }
        if (auto lead = firstActive())
            panel.renderer = &lead->renderer;
        else
            panel.renderer = &renderer;
    }
    // Exactly one duo can own the group's single choreography clock at a time.
    Together duet{};
    double nextDuo{}, nextCheck{};
    unsigned greetings{}, chases{};
    DesktopPet& root() { return owner ? *owner : *this; }
    DesktopPet* slot(int id) {
        return id == 0 ? this : id > 0 && id < SpeciesCount ? extras[id - 1].get() : nullptr;
    }
    bool participating() { return root().duet.owns(cat.species); }
    bool canJoin(bool checking = false) const {
        return ready && !closing && active && shown && !down && !drag && (!menu || checking) &&
               !gates.frozen() && !toy.win && !flight.target.window && Together::available(cat);
    }
    void endDuo() {
        auto& group = root();
        auto& scene = group.duet;
        if (!scene.active())
            return;
        auto l = group.slot(scene.left), r = group.slot(scene.right);
        group.nextDuo = now() + 25.;
        if (l && r)
            scene.finish(l->cat, r->cat);
        else
            scene = {};
        for (auto p : {l, r})
            if (p && p->ready && !p->closing) {
                p->last = now();
                p->sync();
            }
    }
    bool invite(bool automatic, bool preview = false) {
        auto& group = root();
        if (!canJoin(preview) || group.duet.active() ||
            (automatic && (!cfg.social || battery || cfg.mode == 0 || now() < group.nextDuo ||
                           cat.socialWait > 0 || cat.energy < .34)))
            return false;
        if (group.toy.win)
            return false;
        for (auto& p : group.extras)
            if (p && p->toy.win)
                return false;
        DesktopPet* target = nullptr;
        double best = 1e9;
        for (int i = 0; i < SpeciesCount; i++) {
            auto p = group.slot(i);
            if (!p || p == this || !p->canJoin(preview) || p->perch != perch || p->monitor != monitor)
                continue;
            if (automatic &&
                (p->cat.energy < .34 || p->cat.socialWait > 0 ||
                 (p->cat.pose != Idle && p->cat.pose != Sit && p->cat.pose != Walk && p->cat.pose != Run)))
                continue;
            double dx = Together::centre(p->cat) - Together::centre(cat);
            if (automatic && (dx * cat.facing <= 0 || std::abs(dx) > 3.7 * cat.n))
                continue;
            if (std::abs(dx) < best) {
                best = std::abs(dx);
                target = p;
            }
        }
        if (!target)
            return false;
        DesktopPet *l = this, *r = target;
        if (l->cat.x > r->cat.x)
            std::swap(l, r);
        int begin = cat.area.x, end = cat.area.right;
        for (int i = 0; i < SpeciesCount; i++) {
            auto p = group.slot(i);
            if (!p || p == l || p == r || !p->active || !p->shown || p->perch != perch ||
                p->monitor != monitor)
                continue;
            if (p->cat.x + p->cat.n <= l->cat.x)
                begin = std::max(begin, int(std::ceil(p->cat.x + p->cat.n)));
            else if (p->cat.x >= r->cat.x + r->cat.n)
                end = std::min(end, int(p->cat.x));
            else
                return false;
        }
        Together candidate;
        if (!candidate.startPair(l->cat, r->cat, l->cat.species, r->cat.species, begin, end))
            return false;
        if (preview)
            return true;
        group.duet = candidate;
        ++group.greetings;
        l->last = r->last = now();
        group.duet.step(l->cat, r->cat, 0);
        l->sync();
        r->sync();
        return true;
    }
    void advanceDuo(double dt) {
        auto& group = root();
        auto& play = group.duet;
        if (play.right == cat.species) {
            arm(0);
            return;
        }
        auto l = group.slot(play.left), r = group.slot(play.right);
        if (!l || !r || !l->canJoin() || !r->canJoin() || l->perch != r->perch || l->monitor != r->monitor) {
            endDuo();
            return;
        }
        auto before = play.stage;
        if (!play.step(l->cat, r->cat, std::min(.15, dt))) {
            endDuo();
            return;
        }
        if (before != play.stage && play.stage == Together::Out)
            ++group.chases;
        for (int i = 0; i < SpeciesCount; i++) {
            auto p = group.slot(i);
            if (!p || p == l || p == r || !p->active || !p->shown || p->monitor != monitor ||
                p->perch != perch)
                continue;
            if (p->cat.x + p->cat.n > l->cat.x + .1 * l->cat.n && p->cat.x < r->cat.x + .9 * r->cat.n) {
                endDuo();
                return;
            }
        }
        if (perch && now() >= edgeCheck) {
            edgeCheck = now() + .14;
            if (!safeHere() || !r->safeHere()) {
                endDuo();
                edge(false);
                r->edge(false);
                sync();
                r->sync();
                return;
            }
        }
        l->sync();
        r->sync();
    }
    bool safeHere() {
        Platform live;
        return !perch ||
               (live.read(perch, desktop, cat.n) && live.process == perchPid && live.thread == perchTid &&
                EqualRect(&previousEdge, &live.bounds) && live.exposed(cat.x, cat.n));
    }
    void interact() {
        auto& group = owner ? *owner : *this;
        if ((group.cfg.animals & (group.cfg.animals - 1u)) == 0 || cat.pinned || cat.reduced ||
            (cat.pose != Walk && cat.pose != Run))
            return;
        if (cfg.social && !battery && cfg.mode != 0 && !group.duet.active() && cat.socialWait <= 0 &&
            now() >= nextCheck) {
            nextCheck = now() + .62;
            const double chance = cat.species == Corgi ? .46 : cat.species == Midnight ? .17 : .32;
            if (cat.random() < chance && invite(true))
                return;
        }
        for (int i = 0; i < SpeciesCount; i++) {
            auto p = i ? group.extras[i - 1].get() : &group;
            if (!p || p == this || !p->active || p->drag || p->cat.airborne())
                continue;
            if (monitor == p->monitor && perch == p->perch && p->shown && cat.meet(p->cat))
                break;
        }
    }
    void tray() {
        icon.hWnd = host;
        icon.uID = 1;
        icon.uCallbackMessage = trayMessage;
        icon.hIcon = trayGlyph;
        icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        wcscpy_s(icon.szTip, L"TinyPaws");
        registered = Shell_NotifyIconW(registered ? NIM_MODIFY : NIM_ADD, &icon) != FALSE;
        if (!registered && trayRetries++ < 3)
            SetTimer(host, 1, 5000, nullptr);
        else
            KillTimer(host, 1);
        if (registered)
            trayRetries = 0;
    }
    void fit(bool initial = false) {
        MONITORINFO m{sizeof m};
        if (!monitor || !GetMonitorInfoW(monitor, &m)) {
            monitor = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
            if (!GetMonitorInfoW(monitor, &m))
                return;
        }
        auto r = m.rcWork;
        if (r.bottom == m.rcMonitor.bottom)
            r.bottom -= 2;
        Area a{r.left, r.top, r.right, r.bottom};
        if (a.right - a.x < 8 || a.bottom - a.y < 8)
            return;
        int targetSize = a.size(cfg.size, GetDpiForWindow(pet));
        bool changed = targetSize != cat.n || desktop.x != a.x || desktop.y != a.y ||
                       desktop.right != a.right || desktop.bottom != a.bottom;
        if (changed || !cfg.ledges) {
            if (flight.target.window || !cfg.ledges)
                detach();
            if (changed)
                toy.close();
        }
        desktop = a;
        int priorSize = cat.n;
        if (initial || changed || !perch)
            cat.fit(a, targetSize, initial);
        if (drag && targetSize != priorSize) {
            grab.x = scaleGrip(grab.x, priorSize, targetSize);
            grab.y = scaleGrip(grab.y, priorSize, targetSize);
            cat.x = lastDrag.x - grab.x;
            cat.y = lastDrag.y - grab.y;
            cat.bound();
            restartStroke(flick, shake, lastDrag.x, lastDrag.y, now(), GetDpiForWindow(pet), cfg.shake);
        }
        if (perch)
            edge(false);
    }
    void power() {
        SYSTEM_POWER_STATUS s{};
        battery = source >= 0 ? source != 0 : GetSystemPowerStatus(&s) && s.ACLineStatus == 0;
    }
    void releaseIdleWatch() {
        if (idleWatch)
            UnhookWinEvent(idleWatch);
        idleWatch = nullptr;
        watched = nullptr;
    }
    bool watchStill() {
        if (owner)
            return owner->watchStill();
        if (!foreground)
            return false;
        auto w = GetForegroundWindow();
        if (w != watched)
            releaseIdleWatch();
        if (!w || w == GetDesktopWindow() || w == GetShellWindow())
            return true;
        if (idleWatch)
            return true;
        DWORD pid{};
        auto tid = GetWindowThreadProcessId(w, &pid);
        if (!tid || !pid)
            return false;
        if (pid == GetCurrentProcessId())
            return true;
        idleWatch = SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr,
                                    geometryEvent, pid, tid, WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
        if (idleWatch)
            watched = w;
        return idleWatch != nullptr;
    }
    bool needsSlowWatch() const {
        return active && cfg.quiet && !gates.hidden && !gates.locked && !gates.off && !gates.excluded &&
               !gates.suspended &&
               (gates.paused || gates.fullscreen ||
                (cat.pose == Sleeping && (cat.reduced || battery || cfg.mode == 0)));
    }
    void releaseWhenMoving() {
        if (owner) {
            owner->releaseWhenMoving();
            return;
        }
        if (!idleWatch || needsSlowWatch())
            return;
        for (auto& p : extras)
            if (p && p->needsSlowWatch())
                return;
        releaseIdleWatch();
    }
    bool full() {
        if (!cfg.quiet)
            return false;
        HWND w = GetForegroundWindow();
        if (!w || w == pet || w == host || w == panel.hwnd || w == GetDesktopWindow() ||
            w == GetShellWindow() || IsIconic(w))
            return false;
        wchar_t cls[64]{};
        GetClassNameW(w, cls, 64);
        if (!wcscmp(cls, L"WorkerW") || !wcscmp(cls, L"Progman") || !wcscmp(cls, L"Shell_TrayWnd"))
            return false;
        RECT r{};
        MONITORINFO mi{sizeof mi};
        if (!GetWindowRect(w, &r) || !GetMonitorInfoW(monitor, &mi))
            return false;
        auto m = mi.rcMonitor;
        if ((GetWindowLongW(w, GWL_STYLE) & WS_CAPTION) == WS_CAPTION && IsZoomed(w))
            return false;
        return r.left <= m.left && r.right >= m.right && r.top <= m.top && r.bottom >= m.bottom;
    }
    void discardDrag(bool release = false) {
        down = false;
        if (drag) {
            drag = false;
            cat.drop(release, release && cfg.momentum && !(takeShake && shake.reversals)
                                  ? flick.release(now(), cat.n)
                                  : 0.);
        }
        if (GetCapture() == pet)
            ReleaseCapture();
    }
    void arm(int ms) {
        // Precise one-shots on AC only during a drag or opt-in 60 fps motion.
        if (ms > 0 && ms <= 17 && (down || cfg.mode == 3) && !battery && !precisionTried) {
            precisionTried = true;
            smoothTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                                 TIMER_MODIFY_STATE | SYNCHRONIZE);
        }
        HANDLE next = ms > 0 && ms <= 17 && !battery && smoothTimer ? smoothTimer : standardTimer;
        if (!next) {
            PostMessageW(host, WM_CLOSE, 0, 0);
            return;
        }
        if (timer != next) {
            if (timer)
                CancelWaitableTimer(timer);
            timer = next;
        }
        if (!ms) {
            pacing.next = 0;
            CancelWaitableTimer(timer);
            return;
        }
        LARGE_INTEGER due{};
        due.QuadPart =
            -pacing.delay100ns(now(), ms, ms == 17 && timer == smoothTimer && !battery && cfg.mode == 3);

        if (!SetWaitableTimerEx(next, &due, 0, nullptr, nullptr, nullptr, ms >= 500 ? 50 : 0))
            PostMessageW(host, WM_CLOSE, 0, 0);
    }
    void sync(bool force = false) {
        if (!ready || closing)
            return;
        if (!active || gates.frozen() || cat.pinned || cat.reduced) {
            if (toy.win)
                toy.close();
            if (flight.target.window && (!active || cat.pinned || cat.reduced))
                detach();
        }
        if (!active) {
            detach();
            discardDrag();
            if (shown)
                ShowWindow(pet, SW_HIDE);
            shown = false;
            renderer.image.clear();
            renderer.atlas = Tabby{};
            renderer.atlas.species = cat.species;
            renderer.atlas.companions = rasterCompanions;
            renderer.last = -1;
            arm(0);
            return;
        }
        if (gates.frozen())
            discardDrag();
        if (gates.invisible()) {
            if (shown)
                ShowWindow(pet, SW_HIDE);
            shown = false;
        } else {
            int idx = down && !drag && pressFeedback ? first(Happy) : cat.sprite();
            if (cat.pose == Sleeping && (battery || cfg.mode == 0))
                idx = first(Sleeping);
            int x = int(std::round(cat.x)), y = int(std::round(cat.y));
            unsigned coverage = 0;
            if (cfg.mode == 3 && !battery && !down && !cat.reduced && cat.n <= 320 &&
                (cat.pose == Walk || cat.pose == Run)) {
                x = int(std::floor(cat.x));
                coverage = unsigned(std::lround((cat.x - x) * 256));
                if (coverage >= 256) {
                    coverage = 0;
                    ++x;
                }
            }
            if (force || !shown || idx != renderer.last || cat.direction() != renderer.dir ||
                coverage != renderer.residual || x != renderer.left || y != renderer.top ||
                cat.n != renderer.image.width) {
                if (renderer.paint(pet, x, y, cat.n, idx, cat.direction(), force || !shown, coverage)) {
                    double sent = now();
                    intervals[updates % intervals.size()] =
                        presented ? unsigned(std::clamp((sent - presented) * 1e6, 0., 4e9)) : 0;
                    presented = sent;
                    ++updates;
                    failures = 0;
                    if (!shown) {
                        ShowWindow(pet, SW_SHOWNOACTIVATE);
                        shown = true;
                    }
                    auto& displayPanel = owner ? owner->panel : panel;
                    if (owner && displayPanel.renderer == &renderer && displayPanel.hwnd &&
                        !displayPanel.gallery && !displayPanel.about && !IsIconic(displayPanel.hwnd)) {
                        RECT rect{displayPanel.px(displayPanel.mirror(292, 78)), displayPanel.px(23),
                                  displayPanel.px(displayPanel.mirror(292, 78) + 78), displayPanel.px(101)};
                        InvalidateRect(displayPanel.hwnd, &rect, FALSE);
                    }
                    if (panel.hwnd && panel.renderer == &renderer && !panel.gallery &&
                        !IsIconic(panel.hwnd) && !panel.about) {
                        RECT box{panel.px(panel.mirror(292, 78)), panel.px(23),
                                 panel.px(panel.mirror(292, 78) + 78), panel.px(101)};
                        InvalidateRect(panel.hwnd, &box, FALSE);
                    }
                } else {
                    ++errors;
                    if (++failures > 3) {
                        PostMessageW(host, WM_CLOSE, 0, 0);
                        return;
                    }
                    arm(250);
                    return;
                }
            }
        }
        int ms = gates.frozen() ? 0 : cat.delay(cfg.mode, battery);
        if (needsSlowWatch()) {
            if (!watchStill() && (!ms || ms > 2000))
                ms = 2000;
        } else if (root().idleWatch)
            releaseWhenMoving();
        if (perch && !gates.frozen() && (!ms || ms > 350)) {
            const bool resting = cat.pose == Sleeping || cat.pose == Sit || cat.reduced;
            ms = resting && stateWatch && moveWatch ? (battery ? 2000 : 900) : 350;
        }
        if (toy.win && !gates.frozen())
            ms = std::min(ms, battery || cfg.mode == 0 ? 80 : 39);
        if (participating() && !gates.frozen()) {
            if (root().duet.right == cat.species)
                ms = 0;
            else
                ms = battery || cfg.mode == 0 ? 82 : cfg.mode == 3 ? 17 : 42;
        }
        if (down)
            ms = battery ? 24 : 15;
        arm(ms);
    }
    void checkFocus() {
        if (owner)
            return;
        KillTimer(host, 3);
        const bool watch =
            cfg.focus.enabled() && !gates.hidden && !gates.off && !gates.locked && !gates.suspended;
        if (!watch) {
            gates.excluded = false;
            return;
        }
        HWND w = GetForegroundWindow();
        // Foreground can be null during activation. Avoid flashing pets during that gap.
        if (w) {
            wchar_t cls[64]{};
            GetClassNameW(w, cls, 64);
            gates.excluded = w != GetShellWindow() && w != GetDesktopWindow() && !IsIconic(w) &&
                             wcscmp(cls, L"WorkerW") && wcscmp(cls, L"Progman") &&
                             wcscmp(cls, L"Shell_TrayWnd") && cfg.focus.hides(w, GetCurrentProcessId());
        }
        if (!foreground || (!w && gates.excluded))
            SetTimer(host, 3, 1500, nullptr);
    }
    void environment(bool resize) {
        if (!ready)
            return;
        if (resize)
            fit();
        power();
        if (idleWatch && (watched != GetForegroundWindow() || !cfg.quiet || gates.hidden || gates.off ||
                          gates.locked || gates.suspended))
            releaseIdleWatch();
        checkFocus();
        gates.fullscreen = full();
        last = now();
        checkAt = last + 1.;
        sync(resize);
        party(resize);
    }
    void move(POINT p) {
        if (!down)
            return;
        if (!drag && std::max(std::abs(p.x - start.x), std::abs(p.y - start.y)) >= dragThreshold) {
            drag = true;
            toy.close();
            detach();
            pickedAt = now();
            cat.carry(false);
        }
        if (drag) {
            lastDrag = p;
            auto target = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
            if (target && target != monitor) {
                restartStroke(flick, shake, p.x, p.y, now(), GetDpiForWindow(pet), cfg.shake);
                monitor = target;
                fit();
            }
            cat.x = p.x - grab.x;
            cat.y = p.y - grab.y;
            double stamp = now();
            flick.record(p.x, stamp);
            if (takeShake && !cat.shaken && shake.feed(p.x, p.y, stamp)) {
                cat.carry(true);
                nextShake = stamp + 3.5;
            }
            cat.clock = stamp - pickedAt;
            cat.bound();
        }
    }
    void finish() {
        if (!down)
            return;
        bool moved = drag;
        discardDrag(true);
        if (moved) {
            edge(true);
            if (perch)
                cat.drift = 0;
        }
        if (!moved && toy.win) {
            if (!cat.airborne())
                toy.game.toss(cat);
        } else if (!moved && !cat.airborne())
            cat.begin(cat.pose == Sleeping ? Wake : Happy);
        last = now();
        sync();
    }
    void tick() {
        ++wakes;
        double cur = now(), elapsed = cur - last;
        last = cur;
        bool frozen = gates.frozen();
        if (cur >= checkAt && cfg.quiet && !gates.hidden && !gates.locked && !gates.off && !gates.suspended) {
            bool wasFull = gates.fullscreen;
            gates.fullscreen = full();
            if (wasFull != gates.fullscreen && !owner)
                party(false);
            checkAt = cur + 1.;
        }
        if (participating()) {
            if (gates.frozen() || menu)
                endDuo();
            else
                advanceDuo(elapsed);
            return;
        }
        if (!frozen && !gates.frozen() && !menu) {
            if (down) {
                POINT p{};
                if (GetCursorPos(&p) && cur - heldAt > .008)
                    move(p);
                if (!(GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) & 0x8000)) {
                    finish();
                    return;
                }
            } else {
                double dt = std::min(elapsed, cat.pose == Sleeping ? 200. : cat.reduced ? 1.5 : .55);
                if (cfg.focus.avoid && !toy.win && !flight.target.window && !cat.reduced && !cat.pinned &&
                    (cat.pose == Walk || cat.pose == Run) && cur >= nextPointerCheck) {
                    nextPointerCheck = cur + .085;
                    POINT pointer{};
                    if (GetCursorPos(&pointer))
                        cat.makeRoom(pointer.x, pointer.y);
                }
                auto prev = cat.pose;
                if (flight.target.window)
                    fly(dt);
                else
                    cat.advance(dt);
                if (toy.win)
                    advanceToy(std::min(dt, .14));
                else if (cfg.ledges && cfg.explore && !battery && cfg.mode != 0 && !cfg.pin && !cfg.reduce &&
                         !flight.target.window && cur >= nextLeap &&
                         ((cat.pose == Pivot && prev == Peer) || (cat.pose == Walk && cat.clock > 1.15))) {
                    // At most one bounded discovery pass per cooldown, never per animation frame.
                    nextLeap = cur + 27 + cat.random() * 22;
                    if (!leap() && !perch && cat.random() < .3)
                        cat.begin(Listen);
                }
                if (perch && cur >= edgeCheck) {
                    edgeCheck = cur + .16;
                    edge(false);
                }
                if (!toy.win && !flight.target.window)
                    interact();
            }
        }
        sync();
    }
    void apply(bool save) {
        active = (cfg.animals & 1u) != 0;
        cat.speed = cfg.speed(Ginger);
        if (cfg.explore && nextLeap == 0)
            nextLeap = now() + 3.5 + cat.random() * 4;
        if (save)
            panel.error = false;
        panel.recovery = store.recovered;
        cat.pinned = cfg.pin != 0;
        cat.reduced = cfg.reduce != 0;
        if ((cat.pinned || cat.reduced) && (cat.pose == Walk || cat.pose == Run))
            cat.begin(Sit);
        LONG style = GetWindowLongW(pet, GWL_EXSTYLE);
        SetWindowLongW(pet, GWL_EXSTYLE, cfg.pass ? style | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT);
        environment(true);
        if (save)
            panel.error = !store.save(cfg) || panel.error;
        if (panel.hwnd)
            panel.layout();
    }
    void command(int id) {
        if (closing)
            return;
        if (id == TogetherNow && root().duet.active())
            return;
        if (root().duet.active() && id != AboutPage && id != SettingsPage && id != Gallery)
            endDuo();
        if (id == EndGame) {
            stopGames();
            return;
        }
        bool special = (id >= ToyBall && id <= NuzzleNow);
        if (owner && !special &&
            !(id == Nap || id == WakeUp || id == SitNow || id == WalkNow || id == RunNow || id == JumpNow ||
              id == PlayNow || id == PetNow || id == Here || (id >= FeedNow && id <= SniffNow))) {
            PostMessageW(host, WM_COMMAND, id, 0);
            return;
        }
        if (!owner && !active &&
            (special || (id >= WakeUp && id <= Here) || id == Nap || (id >= FeedNow && id <= SniffNow))) {
            if (auto lead = firstActive())
                lead->command(id);
            return;
        }
        if (id == TogetherNow) {
            if (!invite(false) && canJoin()) {
                cat.begin(Listen);
                last = now();
                sync();
            }
            return;
        }
        if (id >= ToyBall && id <= ToyLaser) {
            if (!gates.frozen() && !down && !cat.airborne() && !cat.reduced && !cat.pinned) {
                stopGames();
                if (!toy.open(id, cat))
                    ++errors;
                last = now();
                sync();
            }
            return;
        }
        if (id == LeapToEdge) {
            if (!leap() && !cat.airborne() && !gates.frozen())
                cat.begin(Listen);
            last = now();
            sync();
            return;
        }
        if (id == ReturnFloor) {
            detach();
            last = now();
            sync();
            return;
        }
        if (id == SleepAll)
            stopGames();
        if (id == Nap || (id >= WakeUp && id <= Here) || (id >= FeedNow && id <= SniffNow) ||
            (id >= WiggleNow && id <= NuzzleNow)) {
            toy.close();
            if (flight.target.window) {
                detach();
                if (id != Here) {
                    sync();
                    return;
                }
            }
        }
        if (id >= Pets0 && id <= Pets4) {
            cfg.animals ^= 1u << (id - Pets0);
            apply(true);
            return;
        }
        if (id >= KeyOff && id <= KeyT) {
            if (!bindKey(id - KeyOff)) {
                MessageBoxW(host,
                            t(L"This shortcut is already in use. Choose another.",
                              L"هذا الاختصار مستخدم. اختر اختصارًا آخر."),
                            L"TinyPaws", MB_OK);
                return;
            }
            cfg.hotkey = registeredKey;
            apply(true);
            return;
        }
        bool save = false;
        switch (id) {
        case SaveBehavior:
        case SaveFocus:
        case SavePets:
            apply(true);
            return;
        case Gallery:
            panel.open(false);
            if (panel.hwnd && !panel.gallery && !panel.focusPage && !panel.behaviorPage)
                panel.galleryCommand(Gallery);
            return;
        case Solo:
            cfg.animals = 1;
            apply(true);
            return;
        case Ledges:
            cfg.ledges ^= 1;
            if (!cfg.ledges)
                cfg.explore = 0;
            apply(true);
            return;
        case SleepAll:
            if (active)
                cat.nap();
            for (auto& p : extras)
                if (p)
                    p->cat.nap();
            environment(false);
            return;
        case Slower:
        case NormalSpeed:
        case Faster:
            cfg.activity = id == Slower ? 0 : id == Faster ? 2 : 1;
            apply(true);
            return;
        case Quit:
            PostMessageW(host, WM_CLOSE, 0, 0);
            return;
        case SettingsPage:
        case AboutPage:
            panel.open(id == AboutPage);
            return;
        case Back:
            panel.about = false;
            panel.layout();
            return;
        case FocusMode:
            if (SetTimer(host, 2, 15 * 60 * 1000, nullptr)) {
                gates.hidden = true;
                checkFocus();
                party(false);
            }
            break;
        case Visibility:
            KillTimer(host, 2);
            gates.hidden = !gates.hidden;
            checkFocus();
            gates.fullscreen = full();
            party(false);
            break;
        case Pause:
            gates.paused = !gates.paused;
            party(false);
            break;
        case Pass:
            cfg.pass ^= 1;
            save = true;
            break;
        case Pin:
            cfg.pin ^= 1;
            save = true;
            break;
        case Motion:
            cfg.reduce ^= 1;
            save = true;
            break;
        case Quiet:
            cfg.quiet ^= 1;
            save = true;
            break;
        case Language:
            cfg.arabic ^= 1;
            tray();
            save = true;
            break;
        case Theme:
            cfg.theme = (cfg.theme + 1) % 3;
            save = true;
            break;
        case SizeDown:
            if (cfg.size > 24)
                --cfg.size;
            save = true;
            break;
        case SizeUp:
            if (cfg.size < 160)
                ++cfg.size;
            save = true;
            break;
        case SizeCycle:
            cfg.size = cfg.size < 32    ? 32
                       : cfg.size < 48  ? 48
                       : cfg.size < 64  ? 64
                       : cfg.size < 96  ? 96
                       : cfg.size < 128 ? 128
                                        : 32;
            save = true;
            break;
        case ModeCycle:
            cfg.mode = (cfg.mode + 1) % 4;
            save = true;
            break;
        case Ultra:
        case Normal:
        case Smooth:
        case Fast:
            cfg.mode = id - Ultra;
            save = true;
            break;
        case Nap:
            cat.nap();
            break;
        case WakeUp:
            cat.begin(Wake);
            break;
        case PlayNow:
            cat.begin(Play);
            break;
        case JumpNow:
            cat.begin(Jump);
            break;
        case WalkNow:
            cat.requestGait(Walk);
            break;
        case RunNow:
            cat.requestGait(Run);
            break;
        case BowNow:
            cat.begin(Bow);
            break;
        case PeerNow:
            cat.begin(Peer);
            break;
        case NuzzleNow:
            cat.begin(Nuzzle);
            break;
        case WiggleNow:
            cat.begin(Wiggle);
            break;
        case ReachNow:
            cat.begin(Reach);
            break;
        case ShakeOffNow:
            cat.begin(ShakeOff);
            break;
        case FeedNow:
            cat.begin(Eat);
            break;
        case LookNow:
            cat.begin(Listen);
            break;
        case BatNow:
            cat.begin(Bat);
            break;
        case GroomNow:
            cat.begin(Groom);
            break;
        case SniffNow:
            cat.begin(Sniff);
            break;
        case SitNow:
            cat.easeTo(Sit);
            break;
        case PetNow:
            cat.begin(Happy);
            break;
        case Here: {
            if (owner) {
                owner->gates.hidden = false;
                owner->checkFocus();
                owner->party(false);
            }
            KillTimer(host, 2);
            POINT p{};
            if (GetCursorPos(&p)) {
                detach();
                monitor = MonitorFromPoint(p, MONITOR_DEFAULTTONEAREST);
                fit();
                cat.x = p.x - cat.n / 2;
                cat.y = p.y - cat.n / 2;
                cat.begin(Fall);
                gates.hidden = false;
                checkFocus();
                if (!owner)
                    party(false);
            }
            break;
        }
        default:
            return;
        }
        if (save) {
            apply(true);
            return;
        }
        last = now();
        sync();
    }
    void popup(bool fromPet) {
        if (menu)
            return;
        menu = true;
        discardDrag();
        POINT p{};
        GetCursorPos(&p);
        HMENU m = CreatePopupMenu(), modes = CreatePopupMenu();
        auto add = [&](int id, const wchar_t* label, bool check = false, bool disabled = false) {
            AppendMenuW(m, MF_STRING | (check ? MF_CHECKED : 0) | (disabled ? MF_GRAYED : 0), id, label);
        };
        auto line = [&]() { AppendMenuW(m, MF_SEPARATOR, 0, nullptr); };
        if (!fromPet) {
            add(Visibility,
                gates.hidden ? t(L"Show pets", L"إظهار الحيوانات") : t(L"Hide pets", L"إخفاء الحيوانات"));
            add(Pause, gates.paused ? t(L"Resume", L"متابعة") : t(L"Pause", L"إيقاف مؤقت"));
            add(Here, t(L"Call here", L"استدعاء هنا"));
            add(FocusMode, t(L"Focus for 15 min", L"تركيز لمدة 15 دقيقة"));
            HMENU hot = CreatePopupMenu();
            const wchar_t* labels[] = {t(L"Off", L"متوقف"), L"Ctrl + Alt + P", L"Ctrl + Alt + H",
                                       L"Ctrl + Alt + T"};
            for (int k = 0; k < 4; k++)
                AppendMenuW(hot, MF_STRING | (registeredKey == unsigned(k) ? MF_CHECKED : 0), KeyOff + k,
                            labels[k]);
            AppendMenuW(m, MF_POPUP, UINT_PTR(hot), t(L"Show / hide shortcut", L"اختصار الإخفاء والإظهار"));
            line();
        }
        HMENU pets = CreatePopupMenu();
        AppendMenuW(pets, MF_STRING, Gallery, t(L"Pet gallery…", L"معرض الحيوانات…"));
        AppendMenuW(pets, MF_SEPARATOR, 0, nullptr);
        for (int i = 0; i < SpeciesCount; i++)
            AppendMenuW(pets, MF_STRING | ((cfg.animals & (1u << i)) ? MF_CHECKED : 0), Pets0 + i,
                        menuLabel(i).c_str());
        AppendMenuW(pets, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(pets, MF_STRING, Solo, t(L"Orange cat only", L"القط البرتقالي فقط"));
        AppendMenuW(pets, MF_STRING, SleepAll, t(L"Sleep all", L"تنويم الجميع"));
        AppendMenuW(m, MF_POPUP, UINT_PTR(pets), t(L"My pets", L"حيواناتي"));
        HMENU activity = CreatePopupMenu();
        AppendMenuW(activity, MF_STRING | (cfg.activity == 0 ? MF_CHECKED : 0), Slower,
                    t(L"Relaxed", L"هادئ"));
        AppendMenuW(activity, MF_STRING | (cfg.activity == 1 ? MF_CHECKED : 0), NormalSpeed,
                    t(L"Normal", L"عادي"));
        AppendMenuW(activity, MF_STRING | (cfg.activity == 2 ? MF_CHECKED : 0), Faster,
                    t(L"Energetic", L"نشيط"));
        AppendMenuW(m, MF_POPUP, UINT_PTR(activity), t(L"Activity", L"النشاط"));
        bool stopped = gates.paused;
        auto subject = fromPet ? this : firstActive();
        if (subject && subject->cat.pose == Sleeping)
            add(WakeUp, t(L"Wake up", L"استيقاظ"));
        else
            add(Nap, t(L"Sleep", L"نوم"));
        add(SitNow, t(L"Sit", L"جلوس"), false, stopped);
        add(WalkNow, t(L"Walk", L"مشي"), false, cat.pinned || cat.reduced || stopped);
        add(RunNow, t(L"Run", L"ركض"), false, cat.pinned || cat.reduced || stopped);
        add(JumpNow, t(L"Jump", L"قفز"), false, cat.reduced || stopped);
        add(PlayNow, t(L"Play", L"لعب"), false, stopped);
        HMENU games = CreatePopupMenu();
        const wchar_t* toys[] = {t(L"Bouncy ball", L"كرة مرتدّة"), t(L"Yarn", L"كرة صوف"),
                                 t(L"Butterfly", L"فراشة"), t(L"Feather", L"ريشة"),
                                 t(L"Laser dot", L"نقطة ليزر")};
        for (int j = 0; j < 5; j++)
            AppendMenuW(games,
                        MF_STRING |
                            (!subject || stopped || cat.pinned || cat.reduced || subject->cat.airborne()
                                 ? MF_GRAYED
                                 : 0),
                        ToyBall + j, toys[j]);
        AppendMenuW(games, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(games, MF_STRING | (subject && subject->invite(false, true) ? 0 : MF_GRAYED), TogetherNow,
                    t(L"Play together", L"العب مع رفيق"));
        AppendMenuW(games, MF_STRING, EndGame, t(L"Stop game", L"إنهاء اللعبة"));
        AppendMenuW(m, MF_POPUP, UINT_PTR(games), t(L"Games", L"الألعاب"));
        HMENU tricks = CreatePopupMenu();
        AppendMenuW(tricks, MF_STRING, BowNow, t(L"Play bow", L"دعوة للعب"));
        AppendMenuW(tricks, MF_STRING, PeerNow, t(L"Peek over edge", L"نظرة من الحافة"));
        AppendMenuW(tricks, MF_STRING, NuzzleNow, t(L"Rub cheek", L"حكّ الخد"));
        AppendMenuW(tricks, MF_STRING, WiggleNow, t(L"Wiggle and pounce", L"تأهّب وانقضاض"));
        AppendMenuW(tricks, MF_STRING, ReachNow, t(L"High five", L"رفع الكف"));
        AppendMenuW(tricks, MF_STRING, ShakeOffNow, t(L"Shake off", L"نفض الفرو"));
        AppendMenuW(tricks, MF_STRING, FeedNow, t(L"Offer a snack", L"تقديم وجبة"));
        AppendMenuW(tricks, MF_STRING, SniffNow, t(L"Sniff", L"شمّ الأرض"));
        AppendMenuW(tricks, MF_STRING, LookNow, t(L"Listen", L"الإنصات"));
        AppendMenuW(tricks, MF_STRING, BatNow, t(L"Paw tap", L"مدّ الكف"));
        AppendMenuW(tricks, MF_STRING, GroomNow, t(L"Groom", L"تنظيف الفرو"));
        AppendMenuW(m, MF_POPUP | (stopped ? MF_GRAYED : 0), UINT_PTR(tricks),
                    t(L"More actions", L"حركات إضافية"));
        line();
        HMENU ledges = CreatePopupMenu();
        AppendMenuW(ledges, MF_STRING | (cfg.ledges ? MF_CHECKED : 0), Ledges,
                    t(L"Use visible window edges", L"استخدام حواف النوافذ الظاهرة"));
        AppendMenuW(ledges, MF_STRING | (!cfg.ledges || stopped || cat.pinned || cat.reduced ? MF_GRAYED : 0),
                    LeapToEdge, t(L"Jump to nearby window", L"اقفز إلى نافذة قريبة"));
        AppendMenuW(ledges, MF_STRING, ReturnFloor, t(L"Back to taskbar", L"العودة إلى شريط المهام"));
        AppendMenuW(m, MF_POPUP, UINT_PTR(ledges), t(L"Windows", L"النوافذ"));
        add(Pin, t(L"Pin in place", L"تثبيت في المكان"), cfg.pin != 0);
        add(Pass, t(L"Click through", L"تمرير النقرات"), cfg.pass != 0);
        for (int i = 0; i < 4; i++)
            AppendMenuW(modes, MF_STRING | (cfg.mode == unsigned(i) ? MF_CHECKED : 0), Ultra + i,
                        performance(i, cfg.arabic != 0));
        AppendMenuW(m, MF_POPUP, UINT_PTR(modes), t(L"Performance", L"الأداء"));
        line();
        add(SettingsPage, t(L"Settings…", L"الإعدادات…"));
        add(AboutPage, t(L"About TinyPaws", L"حول TinyPaws"));
        add(Quit, t(L"Exit", L"خروج"));
        SetForegroundWindow(host);
        int id = TrackPopupMenuEx(
            m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY | (cfg.arabic ? TPM_LAYOUTRTL : 0), p.x, p.y,
            host, nullptr);
        DestroyMenu(m);
        PostMessageW(host, WM_NULL, 0, 0);
        menu = false;
        last = now();
        if (id)
            command(id);
        else
            sync();
    }
    LRESULT onPet(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        switch (msg) {
        case edgeMessage:
            pendingEdge = false;
            if (perch && !gates.frozen() && !closing) {
                if (participating() && !safeHere())
                    endDuo();
                edge(false);
                sync();
            }
            return 0;
        case WM_MOUSEACTIVATE:
            return MA_NOACTIVATE;
        case WM_NCHITTEST:
            if (cfg.pass)
                return HTTRANSPARENT;
            break;
        case WM_LBUTTONDOWN:
            if (!gates.frozen() && !cfg.pass) {
                if (participating())
                    endDuo();
                grab = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                start = grab;
                ClientToScreen(w, &start);
                heldAt = now();
                pressFeedback = cat.pose != Sleeping && !cat.airborne();
                takeShake = cfg.shake && !cat.reduced && heldAt >= nextShake;
                int dpi = GetDpiForWindow(w);
                dragThreshold = std::max(2, MulDiv(2, dpi, 96));
                lastDrag = start;
                restartStroke(flick, shake, start.x, start.y, heldAt, dpi, cfg.shake);
                down = true;
                SetCapture(w);
                sync();
            }
            return 0;
        case WM_LBUTTONDBLCLK:
            if (!gates.frozen() && !cfg.pass) {
                discardDrag();
                if (toy.win) {
                    if (!cat.airborne())
                        toy.game.toss(cat);
                } else
                    command(PlayNow);
            }
            return 0;
        case WM_MOUSEMOVE:
            if (down) {
                POINT p{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
                ClientToScreen(w, &p);
                heldAt = now();
                move(p);
                sync();
            } else if (!toy.win && !participating() && !gates.frozen() && !cfg.pass && !cat.airborne() &&
                       cat.pose != Sleeping && now() > hoverAt) {
                TRACKMOUSEEVENT e{sizeof e, TME_HOVER, w, 155};
                TrackMouseEvent(&e);
            }
            return 0;
        case WM_MOUSEHOVER:
            if (!toy.win && !participating() && !down && !gates.frozen() && !cat.airborne() &&
                cat.pose != Sleeping && now() > hoverAt) {
                hoverAt = now() + 2.2;
                command(PetNow);
            }
            return 0;
        case WM_LBUTTONUP:
            finish();
            return 0;
        case WM_CANCELMODE:
        case WM_CAPTURECHANGED:
            if (down) {
                discardDrag();
                sync();
            }
            return 0;
        case WM_RBUTTONUP:
            popup(true);
            return 0;
        case WM_DISPLAYCHANGE:
        case WM_DPICHANGED:
            PostMessageW(host, refresh, 1, 0);
            return 0;
        case WM_CLOSE:
            PostMessageW(host, WM_CLOSE, 0, 0);
            return 0;
        }
        return DefWindowProcW(w, msg, wp, lp);
    }
    LRESULT onHost(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == taskbar && ready) {
            registered = false;
            trayRetries = 0;
            tray();
            environment(true);
            return 0;
        }
        switch (msg) {
        case trayMessage:
            if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU)
                popup(false);
            else if (lp == WM_LBUTTONUP || lp == NIN_KEYSELECT)
                command(SettingsPage);
            return 0;
        case WM_HOTKEY:
            if (registeredKey && wp == 100 + registeredKey)
                command(Visibility);
            return 0;
        case WM_TIMER:
            if (wp == 3) {
                environment(false);
                return 0;
            }
            if (wp == 2) {
                KillTimer(w, 2);
                if (gates.hidden)
                    command(Visibility);
                return 0;
            }
            if (wp == 1 && !registered)
                tray();
            return 0;
        case WM_COMMAND:
            command(LOWORD(wp));
            return 0;
        case stats:
            if (wp == 11 && lp >= 0 && static_cast<size_t>(lp) < intervals.size())
                return intervals[lp];
            switch (wp) {
            case 0:
                return updates;
            case 1:
                return wakes;
            case 2:
                return cat.pose;
            case 3:
                return registered;
            case 4:
                return errors;
            case 5:
                return cfg.size;
            case 6:
                return store.portable;
            case 7:
                return cfg.arabic;
            case 8:
                return panel.dark;
            case 9:
                return panel.error;
            case 10:
                return dpiSafe();
            case 16:
                return panel.gallery ? panel.previewFrame : -1;
            case 17: {
                int count = 0;
                for (auto& surface : panel.portraits)
                    if (surface.dc)
                        ++count;
                return count;
            }
            case 18:
                return perch != nullptr;
            case 19:
                return flight.target.window != nullptr;
            case 20:
                return toy.game.type;
            case 21:
                return toy.game.contacts;
            case 22:
                return toy.game.tosses;
            case 24:
                return duet.stage;
            case 25:
                return greetings;
            case 26:
                return chases;
            case 27:
                return battery;
            case 28:
                return cfg.social;
            case 29:
                return cfg.explore;
            case 30:
                return cfg.momentum;
            case 31:
                return cfg.shake;
            case 32:
                return cfg.ledges;
            case 33:
                return liveCorrections;
            case 34:
                return evasions;
            case 35:
                return int(cat.facing);
            case 36:
                return int(renderer.last);
            case 23:
                return moveWatch != nullptr && stateWatch != nullptr;
            case 14:
                return cfg.animals;
            case 15:
                return int(renderer.atlas.retained);
            case 12:
                return cat.shaken;
            case 13:
                return cat.afterShake;
            }
            return -1;
        case WM_WTSSESSION_CHANGE:
            if (wp == WTS_SESSION_LOCK)
                gates.locked = true;
            if (wp == WTS_SESSION_UNLOCK)
                gates.locked = false;
            environment(false);
            return 0;
        case WM_POWERBROADCAST:
            if (wp == PBT_POWERSETTINGCHANGE && lp) {
                auto p = reinterpret_cast<POWERBROADCAST_SETTING*>(lp);
                if (p->PowerSetting == GUID_CONSOLE_DISPLAY_STATE && p->DataLength == 4)
                    gates.off = (p->Data[0] == 0);
            }
            if (wp == PBT_POWERSETTINGCHANGE && lp) {
                auto setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(lp);
                if (setting->PowerSetting == GUID_ACDC_POWER_SOURCE && setting->DataLength == sizeof(DWORD)) {
                    DWORD code{};
                    memcpy(&code, setting->Data, sizeof code);
                    if (code <= 2)
                        source = int(code);
                }
            }
            if (wp == PBT_APMPOWERSTATUSCHANGE || wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
                source = -1;
            if (wp == PBT_APMSUSPEND)
                gates.suspended = true;
            if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND)
                gates.suspended = false;
            environment(false);
            return TRUE;
        case WM_SETTINGCHANGE:
        case WM_DISPLAYCHANGE:
            environment(true);
            return 0;
        case refresh:
            pendingWatch = false;
            environment(wp != 0);
            return 0;
        case WM_CLOSE:
            closing = true;
            PostQuitMessage(0);
            return 0;
        case WM_ENDSESSION:
            if (wp) {
                closing = true;
                PostQuitMessage(0);
            }
            return 0;
        }
        return DefWindowProcW(w, msg, wp, lp);
    }
    int dpiSafe() const { return pet ? int(GetDpiForWindow(pet)) : 0; }
    bool init();
    int run() {
        MSG msg{};
        while (!closing) {
            HANDLE timers[SpeciesCount]{timer};
            DesktopPet* slots[SpeciesCount]{this};
            DWORD n = 1;
            for (auto& child : extras)
                if (child) {
                    timers[n] = child->timer;
                    slots[n++] = child.get();
                }
            DWORD result = MsgWaitForMultipleObjectsEx(n, timers, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            if (result == WAIT_FAILED)
                return 10;
            if (result < n)
                slots[result]->tick();
            for (int i = 0; i < 100 && PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE); i++) {
                if (msg.message == WM_QUIT) {
                    closing = true;
                    break;
                }
                if (panel.hwnd && IsDialogMessageW(panel.hwnd, &msg))
                    continue;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }
        return failures > 3 ? 11 : 0;
    }
    ~DesktopPet() {
        closing = true;
        ready = false;
        stopWatch();
        toy.close();
        if (owner)
            host = nullptr;
        else
            for (auto& p : extras)
                p.reset();
        if (registeredKey)
            UnregisterHotKey(host, 100 + registeredKey);
        releaseIdleWatch();
        if (foreground)
            UnhookWinEvent(foreground);
        if (powerSource)
            UnregisterPowerSettingNotification(powerSource);
        if (display)
            UnregisterPowerSettingNotification(display);
        if (host)
            WTSUnRegisterSessionNotification(host);
        if (registered)
            Shell_NotifyIconW(NIM_DELETE, &icon);
        if (panel.hwnd)
            DestroyWindow(panel.hwnd);
        if (pet)
            DestroyWindow(pet);
        if (host)
            DestroyWindow(host);
        if (trayGlyph)
            DestroyIcon(trayGlyph);
        if (mainGlyph)
            DestroyIcon(mainGlyph);
        if (standardTimer)
            CloseHandle(standardTimer);
        if (smoothTimer)
            CloseHandle(smoothTimer);
    }
};
DesktopPet* app{};
void CALLBACK platformEvent(HWINEVENTHOOK hook, DWORD, HWND w, LONG obj, LONG child, DWORD, DWORD) {
    if (!app || !app->ready || !w || obj != OBJID_WINDOW || child != CHILDID_SELF)
        return;
    auto queue = [&](DesktopPet& p) {
        if (p.perch == w && (hook == p.moveWatch || hook == p.stateWatch) && !p.pendingEdge &&
            !p.gates.frozen() && !p.closing)
            p.pendingEdge = PostMessageW(p.pet, edgeMessage, 0, 0) != FALSE;
    };
    queue(*app);
    for (auto& p : app->extras)
        if (p)
            queue(*p);
}
void CALLBACK geometryEvent(HWINEVENTHOOK hook, DWORD, HWND w, LONG obj, LONG child, DWORD, DWORD) {
    if (app && app->ready && !app->closing && hook == app->idleWatch && w && w == app->watched &&
        obj == OBJID_WINDOW && child == CHILDID_SELF && !app->pendingWatch) {
        bool changed = app->gates.fullscreen != app->full();
        for (auto& p : app->extras)
            if (p && p->gates.fullscreen != p->full())
                changed = true;
        if (changed)
            app->pendingWatch = PostMessageW(app->host, refresh, 0, 0) != FALSE;
    }
}
void CALLBACK foregroundEvent(HWINEVENTHOOK, DWORD, HWND, LONG, LONG, DWORD, DWORD) {
    if (app && app->ready && !app->gates.hidden && !app->gates.off && !app->gates.locked &&
        !app->gates.suspended && (app->cfg.quiet || app->cfg.focus.enabled()))
        PostMessageW(app->host, refresh, 0, 0);
}
bool DesktopPet::init() {
    instance = GetModuleHandleW(nullptr);
    INITCOMMONCONTROLSEX controls{sizeof controls, ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&controls);
    auto load = [&](int n) { return HICON(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, n, n, 0)); };
    mainGlyph = load(GetSystemMetrics(SM_CXICON));
    trayGlyph = load(GetSystemMetrics(SM_CXSMICON));
    WNDCLASSEXW cls{sizeof cls};
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    cls.hIcon = mainGlyph;
    cls.hIconSm = trayGlyph;
    cls.lpszClassName = controllerClass;
    cls.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT { return app->onHost(w, m, a, b); };
    if (!RegisterClassExW(&cls))
        return false;
    cls.lpszClassName = panelClass;
    cls.lpfnWndProc = Panel::proc;
    if (!RegisterClassExW(&cls))
        return false;
    cls.lpszClassName = petClass;
    cls.style = CS_DBLCLKS;
    cls.hCursor = LoadCursorW(nullptr, IDC_HAND);
    cls.lpfnWndProc = [](HWND w, UINT m, WPARAM a, LPARAM b) -> LRESULT {
        if (m == WM_NCCREATE)
            SetWindowLongPtrW(w, GWLP_USERDATA,
                              LONG_PTR(reinterpret_cast<CREATESTRUCTW*>(b)->lpCreateParams));
        auto who = reinterpret_cast<DesktopPet*>(GetWindowLongPtrW(w, GWLP_USERDATA));
        return who ? who->onPet(w, m, a, b) : DefWindowProcW(w, m, a, b);
    };
    if (!RegisterClassExW(&cls))
        return false;
    host = CreateWindowExW(WS_EX_TOOLWINDOW, controllerClass, L"TinyPaws", WS_POPUP, 0, 0, 0, 0, nullptr,
                           nullptr, instance, nullptr);
    timer = standardTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    if (!host || !timer)
        return false;
    if (!store.locate())
        store.blocked = true;
    cfg = store.load();
    if (!bindKey(cfg.hotkey))
        cfg.hotkey = 0;
    pet = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED | WS_EX_TOPMOST, petClass,
                          L"TinyPaws", WS_POPUP, 0, 0, 64, 64, nullptr, nullptr, instance, this);
    if (!pet)
        return false;
    renderer.atlas.companions = rasterCompanions;
    panel.controller = host;
    panel.previewSource = rasterCompanions;
    panel.cfg = &cfg;
    panel.renderer = &renderer;
    panel.error = store.blocked;
    cat.seed = uint32_t(GetTickCount64()) | 1u;
    fit(true);
    cat.begin(Walk);
    ready = true;
    foreground = SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND, nullptr, foregroundEvent,
                                 0, 0, WINEVENT_OUTOFCONTEXT);
    apply(false);
    display =
        RegisterPowerSettingNotification(host, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
    powerSource =
        RegisterPowerSettingNotification(host, &GUID_ACDC_POWER_SOURCE, DEVICE_NOTIFY_WINDOW_HANDLE);
    WTSRegisterSessionNotification(host, NOTIFY_FOR_THIS_SESSION);
    tray();
    return true;
}
} // namespace paws
int WINAPI wWinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int) {
    using namespace paws;
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    HANDLE singleton = CreateMutexW(nullptr, FALSE, L"Local\\TinyPaws.DesktopPet.alpha1");
    if (!singleton)
        return 2;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (HWND existing = FindWindowW(controllerClass, nullptr))
            PostMessageW(existing, WM_COMMAND, SettingsPage, 0);
        CloseHandle(singleton);
        return 0;
    }
    if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
        CloseHandle(singleton);
        return 3;
    }
    int code = 4;
    {
        DesktopPet desktop;
        app = &desktop;
        if (desktop.init())
            code = desktop.run();
    }
    app = nullptr;
    CoUninitialize();
    CloseHandle(singleton);
    return code;
}
