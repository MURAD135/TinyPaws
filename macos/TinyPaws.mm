// TinyPaws macOS source preview. Created & Developed by Murad Adnan Khayoon.
// The panels never request keyboard focus. No accessibility, capture or input-monitoring APIs.
#import <AppKit/AppKit.h>
#include "Desktop.hpp"
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace paws;
using tiny_mac::Box;
using tiny_mac::Desktop;
static double stamp() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
static Box visibleBox(NSScreen* screen) {
    const NSRect r = screen.visibleFrame;
    return {int(std::ceil(NSMinX(r))), int(std::ceil(NSMinY(r))) + 1, int(std::floor(NSWidth(r))),
            int(std::floor(NSHeight(r))) - 1};
}
static NSScreen* screenAtPoint(NSPoint p) {
    for (NSScreen* s in NSScreen.screens)
        if (NSPointInRect(p, s.frame))
            return s;
    return NSScreen.mainScreen ?: NSScreen.screens.firstObject;
}
static NSString* local(BOOL rtl, NSString* key) {
    auto directory = [NSBundle.mainBundle pathForResource:rtl ? @"ar" : @"en" ofType:@"lproj"];
    NSBundle* bundle = directory ? [NSBundle bundleWithPath:directory] : NSBundle.mainBundle;
    return [bundle localizedStringForKey:key value:key table:@"Localizable"];
}

@interface TPWindow : NSPanel
@end
@implementation TPWindow
- (BOOL)canBecomeKeyWindow {
    return NO;
}
- (BOOL)canBecomeMainWindow {
    return NO;
}
@end

@class TPView;
@protocol TPInput <NSObject>
- (void)input:(NSEvent*)event forSlot:(int)idx;
- (void)context:(NSEvent*)event view:(TPView*)view;
@end

@interface TPView : NSView
@property(nonatomic, weak) id<TPInput> receiver;
@property(nonatomic) int slot;
@property(nonatomic, strong) NSImage* strip;
@property(nonatomic) int cell;
@property(nonatomic) int band;
@property(nonatomic) int across;
@property(nonatomic) BOOL facingLeft;
@end
@implementation TPView
- (BOOL)isOpaque {
    return NO;
}
- (BOOL)acceptsFirstMouse:(NSEvent*)event {
    (void)event;
    return YES;
}
- (BOOL)mouseDownCanMoveWindow {
    return NO;
}
- (void)mouseDown:(NSEvent*)e {
    [self.receiver input:e forSlot:self.slot];
}
- (void)mouseDragged:(NSEvent*)e {
    [self.receiver input:e forSlot:self.slot];
}
- (void)mouseUp:(NSEvent*)e {
    [self.receiver input:e forSlot:self.slot];
}
- (void)rightMouseDown:(NSEvent*)e {
    [self.receiver context:e view:self];
}
- (void)drawRect:(NSRect)dirty {
    (void)dirty;
    [[NSColor clearColor] setFill];
    NSRectFillUsingOperation(self.bounds, NSCompositingOperationCopy);
    if (!self.strip || self.across <= 0)
        return;
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext.imageInterpolation = NSImageInterpolationHigh;
    if (self.facingLeft) {
        NSAffineTransform* flip = [NSAffineTransform transform];
        [flip translateXBy:NSWidth(self.bounds) yBy:0];
        [flip scaleXBy:-1 yBy:1];
        [flip concat];
    }
    NSSize s = self.strip.size;
    CGFloat n = s.width / self.across;
    [self.strip drawInRect:self.bounds
                  fromRect:NSMakeRect(self.cell * n, 0, n, s.height)
                 operation:NSCompositingOperationSourceOver
                  fraction:1.0
            respectFlipped:NO
                     hints:nil];
    [NSGraphicsContext restoreGraphicsState];
}
@end

namespace {
enum MenuAction {
    Languages = 500,
    ToggleHide,
    TogglePause,
    TogglePass,
    AllSleep,
    ToggleSocial,
    ToggleAvoid,
    TogglePin,
    ToggleReduce,
    ToggleMomentum,
    LevelShake,
    ShowAbout,
    StopApp,
    PetMask = 600,
    ChooseMode = 620,
    ChooseSize = 630,
    ChoosePace = 640
};
constexpr int scales[] = {32, 48, 64, 96, 128};
NSString* titleFor(int k, BOOL ar) {
    switch (k) {
    case Midnight:
        return local(ar, @"Black cat");
    case Corgi:
        return local(ar, @"Corgi");
    case Penguin:
        return local(ar, @"Penguin");
    case Bunny:
        return local(ar, @"White rabbit");
    default:
        return local(ar, @"Orange cat");
    }
}
} // namespace

@interface TPController : NSObject <NSApplicationDelegate, TPInput, NSMenuDelegate> {
    Desktop _world;
    TPWindow* __strong _windows[SpeciesCount + 1];
    TPView* __strong _views[SpeciesCount + 1];
    NSCache<NSString*, NSImage*>* _cache;
    NSStatusItem* _tray;
    NSTimer* _timer;
    BOOL _rtl, _pass, _sessionAway, _screenOff, _asleep, _shuttingDown;
}
- (void)refresh;
- (void)menuNeedsUpdate:(NSMenu*)menu;
- (void)choose:(NSMenuItem*)sender;
@end

@implementation TPController
- (void)readPreferences {
    NSUserDefaults* d = NSUserDefaults.standardUserDefaults;
    BOOL useArabic = [NSLocale.preferredLanguages.firstObject hasPrefix:@"ar"];
    [d registerDefaults:@{
        @"pets" : @1,
        @"size" : @64,
        @"mode" : @1,
        @"shake" : @1,
        @"arabic" : @(useArabic),
        @"pace0" : @1, @"pace1" : @1, @"pace2" : @1, @"pace3" : @1, @"pace4" : @1,
        @"social" : @YES,
        @"inertia" : @YES
    }];
    _world.mask = unsigned([d integerForKey:@"pets"]) & 31U;
    for (int i = 0; i < SpeciesCount; i++)
        _world.setActivity(i, int([d integerForKey:[NSString stringWithFormat:@"pace%d", i]]));
    _world.units = std::clamp(int([d integerForKey:@"size"]), 24, 160);
    _world.mode = std::clamp(int([d integerForKey:@"mode"]), 0, 3);
    _world.shakeLevel = std::clamp(int([d integerForKey:@"shake"]), 0, 3);
    _world.social = [d boolForKey:@"social"];
    _world.momentum = [d boolForKey:@"inertia"];
    _world.avoid = [d boolForKey:@"avoid"];
    _world.pinned = [d boolForKey:@"pin"];
    _world.reduce = [d boolForKey:@"reduce"];
    _rtl = [d boolForKey:@"arabic"];
    _pass = [d boolForKey:@"pass"];
}
- (void)savePreferences {
    NSUserDefaults* d = NSUserDefaults.standardUserDefaults;
    [d setInteger:_world.mask forKey:@"pets"];
    for (int i = 0; i < SpeciesCount; i++)
        [d setInteger:_world.activity[i] forKey:[NSString stringWithFormat:@"pace%d", i]];
    [d setInteger:_world.mode forKey:@"mode"];
    [d setInteger:_world.units forKey:@"size"];
    [d setInteger:_world.shakeLevel forKey:@"shake"];
    [d setBool:_world.social forKey:@"social"];
    [d setBool:_world.momentum forKey:@"inertia"];
    [d setBool:_world.avoid forKey:@"avoid"];
    [d setBool:_world.pinned forKey:@"pin"];
    [d setBool:_world.reduce forKey:@"reduce"];
    [d setBool:_rtl forKey:@"arabic"];
    [d setBool:_pass forKey:@"pass"];
}
- (void)applicationDidFinishLaunching:(NSNotification*)note {
    (void)note;
    NSString* identifier = NSBundle.mainBundle.bundleIdentifier;
    if (identifier && [NSRunningApplication runningApplicationsWithBundleIdentifier:identifier].count > 1) {
        [NSApp terminate:nil];
        return;
    }
    [self readPreferences];
    _cache = [NSCache new];
    _cache.countLimit = 14;
    _cache.totalCostLimit = 9 * 1024 * 1024;
    _world.lowPower = NSProcessInfo.processInfo.isLowPowerModeEnabled;
    _tray = [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    NSImage* icon = [[NSImage alloc] initWithContentsOfFile:[NSBundle.mainBundle pathForResource:@"Menu"
                                                                                          ofType:@"png"]];
    if (icon) {
        icon.size = NSMakeSize(18, 18);
        _tray.button.image = icon;
    } else
        _tray.button.title = @"TP";
    _tray.button.toolTip = @"TinyPaws";
    NSNotificationCenter* workspace = NSWorkspace.sharedWorkspace.notificationCenter;
    for (NSNotificationName name in @[
             NSWorkspaceScreensDidSleepNotification, NSWorkspaceScreensDidWakeNotification,
             NSWorkspaceSessionDidBecomeActiveNotification, NSWorkspaceSessionDidResignActiveNotification,
             NSWorkspaceWillSleepNotification, NSWorkspaceDidWakeNotification
         ])
        [workspace addObserver:self selector:@selector(powerChanged:) name:name object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self
                                           selector:@selector(powerChanged:)
                                               name:NSProcessInfoPowerStateDidChangeNotification
                                             object:nil];
    [NSNotificationCenter.defaultCenter addObserver:self
                                           selector:@selector(screensChanged:)
                                               name:NSApplicationDidChangeScreenParametersNotification
                                             object:nil];
    Box work = visibleBox(NSScreen.mainScreen ?: NSScreen.screens.firstObject);
    if (!work.usable())
        work = Box{0, 0, 1280, 720};
    _world.start(work, stamp(), arc4random());
    NSMenu* menu = [[NSMenu alloc] initWithTitle:local(_rtl, @"TinyPaws")];
    menu.delegate = self;
    _tray.menu = menu;
    [self menuNeedsUpdate:menu];
    [self refresh];
}
- (void)applicationWillTerminate:(NSNotification*)note {
    (void)note;
    _shuttingDown = YES;
    [_timer invalidate];
    _timer = nil;
    [NSNotificationCenter.defaultCenter removeObserver:self];
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:self];
    if (_tray)
        [NSStatusBar.systemStatusBar removeStatusItem:_tray];
    for (int i = 0; i <= SpeciesCount; i++) {
        [_windows[i] orderOut:nil];
        _windows[i] = nil;
        _views[i] = nil;
    }
    [_cache removeAllObjects];
}
- (void)powerChanged:(NSNotification*)note {
    if (!NSThread.isMainThread) {
        [self performSelectorOnMainThread:@selector(powerChanged:) withObject:note waitUntilDone:NO];
        return;
    }
    if ([note.name isEqual:NSWorkspaceSessionDidResignActiveNotification])
        _sessionAway = YES;
    if ([note.name isEqual:NSWorkspaceSessionDidBecomeActiveNotification])
        _sessionAway = NO;
    if ([note.name isEqual:NSWorkspaceScreensDidSleepNotification])
        _screenOff = YES;
    if ([note.name isEqual:NSWorkspaceScreensDidWakeNotification])
        _screenOff = NO;
    if ([note.name isEqual:NSWorkspaceWillSleepNotification])
        _asleep = YES;
    if ([note.name isEqual:NSWorkspaceDidWakeNotification])
        _asleep = NO;
    _world.suspended = _screenOff || _sessionAway || _asleep;
    _world.lowPower = NSProcessInfo.processInfo.isLowPowerModeEnabled;
    _world.cancel(stamp());
    [self refresh];
}
- (void)screensChanged:(NSNotification*)note {
    (void)note;
    const double now = stamp();
    _world.cancel(now);
    for (int i = 0; i < SpeciesCount; i++) {
        Cat& c = _world.pets[i].c;
        NSScreen* s = screenAtPoint(NSMakePoint(c.x + c.n * .5, Box::cocoaY(c) + c.n * .5));
        if (s)
            _world.place(i, visibleBox(s), now);
    }
    [self refresh];
}
- (void)createSlot:(int)i {
    if (_windows[i])
        return;
    NSRect rect = NSMakeRect(0, 0, 64, 64);
    TPWindow* p = [[TPWindow alloc]
        initWithContentRect:rect
                  styleMask:NSWindowStyleMaskNonactivatingPanel | NSWindowStyleMaskBorderless
                    backing:NSBackingStoreBuffered
                      defer:YES];
    p.opaque = NO;
    p.backgroundColor = NSColor.clearColor;
    p.hasShadow = NO;
    p.level = NSFloatingWindowLevel;
    p.hidesOnDeactivate = NO;
    p.releasedWhenClosed = NO;
    p.movable = NO;
    p.collectionBehavior = NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorStationary |
                           NSWindowCollectionBehaviorIgnoresCycle | NSWindowCollectionBehaviorFullScreenNone;
    TPView* v = [[TPView alloc] initWithFrame:rect];
    v.receiver = self;
    v.slot = i;
    v.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
    [v setAccessibilityElement:YES];
    [v setAccessibilityRole:NSAccessibilityImageRole];
    [v setAccessibilityLabel:i == SpeciesCount ? local(_rtl, @"Toy") : titleFor(i, _rtl)];
    p.contentView = v;
    _windows[i] = p;
    _views[i] = v;
}
- (NSImage*)strip:(NSString*)name {
    NSImage* image = [_cache objectForKey:name];
    if (image)
        return image;
    NSString* file = [NSBundle.mainBundle pathForResource:name ofType:@"png"];
    if (!file)
        return nil;
    image = [[NSImage alloc] initWithContentsOfFile:file];
    if (image && image.isValid) {
        NSSize size = image.size;
        [_cache setObject:image forKey:name cost:NSUInteger(size.width * size.height * 4)];
        return image;
    }
    return nil;
}
- (void)present:(int)i at:(NSRect)rect row:(int)band cell:(int)cell flip:(BOOL)flip {
    [self createSlot:i];
    TPWindow* win = _windows[i];
    TPView* view = _views[i];
    win.ignoresMouseEvents = _pass || i == SpeciesCount;
    NSImage* strip = view.strip;
    if (!strip || view.band != band) {
        NSString* key = i == SpeciesCount ? [NSString stringWithFormat:@"toy%d", band]
                                          : [NSString stringWithFormat:@"p%d-%d", i, band];
        strip = [self strip:key];
    }
    if (!strip) {
        [win orderOut:nil];
        return;
    }
    if (view.strip != strip || view.cell != cell || view.facingLeft != flip) {
        view.strip = strip;
        view.band = band;
        view.cell = cell;
        view.facingLeft = flip;
        view.across = i == SpeciesCount ? 12 : columns;
        [view setNeedsDisplay:YES];
    }
    if (!NSEqualRects(rect, win.frame))
        [win setFrame:rect display:NO];
    if (!win.isVisible)
        [win orderFrontRegardless];
}
- (void)pulse:(NSTimer*)timer {
    if (timer == _timer)
        [self refresh];
}
- (void)refresh {
    [_timer invalidate];
    _timer = nil;
    if (_shuttingDown)
        return;
    const double t = stamp();
    const bool visible = !_world.suspended && !_world.hidden;
    NSPoint pointer = NSZeroPoint;
    if (!_world.blocked() && (_world.avoid || _world.toy.type == ToyLaser))
        pointer = NSEvent.mouseLocation;
    double wait = _world.tick(t, pointer.x, pointer.y);
    for (int i = 0; i < SpeciesCount; i++) {
        if (!visible || !_world.live(i)) {
            [_windows[i] orderOut:nil];
            if (!_world.live(i)) {
                _windows[i] = nil;
                _views[i] = nil;
            }
            continue;
        }
        auto& pet = _world.pets[i];
        Cat& c = pet.c;
        int id =
            pet.pressed && !pet.carrying && !c.airborne() && c.pose != Sleeping ? first(Happy) : c.sprite();
        if (c.pose == Sleeping && (_world.mode == 0 || _world.lowPower))
            id = first(Sleeping);
        [self present:i
                   at:NSMakeRect(c.x, Box::cocoaY(c), c.n, c.n)
                  row:id / columns
                 cell:id % columns
                 flip:c.direction() < 0];
    }
    if (_world.player >= 0 && visible && !_world.paused) {
        const auto& game = _world.toy;
        CGFloat n = std::max(12., _world.pets[_world.player].c.n * .38);
        [self present:SpeciesCount
                   at:NSMakeRect(game.x - n * .5, -game.y - n * .5, n, n)
                  row:game.type - ToyBall
                 cell:game.frame()
                 flip:NO];
    } else {
        [_windows[SpeciesCount] orderOut:nil];
        _views[SpeciesCount].strip = nil;
    }
    if (wait > 0 && visible && !_world.paused) {
        wait = std::max(.004, wait - (stamp() - t));
        _timer = [NSTimer timerWithTimeInterval:wait
                                         target:self
                                       selector:@selector(pulse:)
                                       userInfo:nil
                                        repeats:NO];
        _timer.tolerance = wait > .4 ? .04 : .001;
        [NSRunLoop.mainRunLoop addTimer:_timer forMode:NSRunLoopCommonModes];
    }
}
- (void)input:(NSEvent*)e forSlot:(int)i {
    if (_pass || i >= SpeciesCount || !_world.live(i))
        return;
    NSPoint p = NSEvent.mouseLocation;
    double t = stamp();
    switch (e.type) {
    case NSEventTypeLeftMouseDown:
        _world.press(i, p.x, p.y, t);
        break;
    case NSEventTypeLeftMouseDragged:
        _world.drag(i, visibleBox(screenAtPoint(p)), p.x, p.y, t);
        break;
    case NSEventTypeLeftMouseUp:
        _world.release(i, int(e.clickCount), t);
        break;
    default:
        return;
    }
    [self refresh];
}
- (NSMenuItem*)add:(NSMenu*)menu
             title:(NSString*)title
              code:(NSInteger)tag
              slot:(int)i
           checked:(BOOL)selected {
    NSMenuItem* m = [[NSMenuItem alloc] initWithTitle:title
                                               action:tag ? @selector(choose:) : NULL
                                        keyEquivalent:@""];
    m.target = self;
    m.tag = tag;
    m.representedObject = @(i);
    m.state = selected ? NSControlStateValueOn : NSControlStateValueOff;
    [menu addItem:m];
    return m;
}
- (NSMenu*)submenu:(NSString*)title inMenu:(NSMenu*)menu {
    NSMenuItem* parent = [self add:menu title:title code:0 slot:0 checked:NO];
    NSMenu* sub = [[NSMenu alloc] initWithTitle:title];
    sub.userInterfaceLayoutDirection =
        _rtl ? NSUserInterfaceLayoutDirectionRightToLeft : NSUserInterfaceLayoutDirectionLeftToRight;
    parent.submenu = sub;
    return sub;
}
- (NSMenu*)actions:(int)i {
    auto t = [&](NSString* key) { return local(_rtl, key); };
    NSMenu* m = [[NSMenu alloc] initWithTitle:local(_rtl, @"TinyPaws")];
    m.userInterfaceLayoutDirection =
        _rtl ? NSUserInterfaceLayoutDirectionRightToLeft : NSUserInterfaceLayoutDirectionLeftToRight;
    [self add:m title:titleFor(i, _rtl) code:0 slot:i checked:NO];
    [m addItem:NSMenuItem.separatorItem];
    NSMenu* activity = [self submenu:t(@"Activity") inMenu:m];
    NSArray<NSString*>* levels = @[ t(@"Relaxed"), t(@"Balanced"), t(@"Energetic") ];
    for (int j = 0; j < 3; j++)
        [self add:activity title:levels[j] code:ChoosePace + j slot:i checked:_world.activity[i] == j];
    auto item = [&](int key, NSString* label) {
        if (_world.offered(i, key))
            [self add:m title:label code:key slot:i checked:NO];
    };
    if (_world.pets[i].c.pose == Sleeping)
        item(WakeUp, t(@"Wake up"));
    else
        item(Nap, t(@"Sleep"));
    item(SitNow, t(@"Sit"));
    item(WalkNow, t(@"Walk"));
    item(RunNow, t(@"Run"));
    item(JumpNow, t(@"Jump"));
    item(NuzzleNow, t(@"Rub cheek"));
    item(BowNow, t(@"Play bow"));
    item(FeedNow, t(@"Offer a snack"));
    [m addItem:NSMenuItem.separatorItem];
    if (_world.mask & (_world.mask - 1))
        item(TogetherNow, t(@"Play together"));
    NSArray<NSString*>* names = @[ t(@"Ball"), t(@"Yarn"), t(@"Butterfly"), t(@"Feather"), t(@"Laser dot") ];
    for (int j = 0; j < 5; j++)
        item(ToyBall + j, names[j]);
    item(EndGame, t(@"End game"));
    return m;
}
- (void)context:(NSEvent*)event view:(TPView*)view {
    if (view.slot < SpeciesCount && !_pass)
        [NSMenu popUpContextMenu:[self actions:view.slot] withEvent:event forView:view];
}
- (void)menuNeedsUpdate:(NSMenu*)menu {
    // Menus can outlive a pose. Rebuild on opening, never on the animation clock.
    if (_shuttingDown || menu != _tray.menu)
        return;
    [menu removeAllItems];
    auto t = [&](NSString* key) { return local(_rtl, key); };
    menu.userInterfaceLayoutDirection =
        _rtl ? NSUserInterfaceLayoutDirectionRightToLeft : NSUserInterfaceLayoutDirectionLeftToRight;
    auto row = [&](int key, NSString* label, BOOL on) {
        [self add:menu title:label code:key slot:0 checked:on];
    };
    row(0, t(@"TinyPaws · 0.5.0-alpha.1"), NO);
    row(0, t(@"Developed by Murad Adnan Khayoon"), NO);
    [menu addItem:NSMenuItem.separatorItem];
    row(ToggleHide, _world.hidden ? t(@"Show pets") : t(@"Hide pets"), NO);
    row(TogglePause, _world.paused ? t(@"Resume") : t(@"Pause"), NO);
    row(TogglePass, t(@"Click through"), _pass);
    NSMenu* animals = [self submenu:t(@"My pets") inMenu:menu];
    for (int i = 0; i < SpeciesCount; i++)
        [self add:animals title:titleFor(i, _rtl) code:PetMask + i slot:i checked:_world.live(i)];
    int focus = 0;
    while (focus < SpeciesCount && !_world.live(focus))
        ++focus;
    if (focus < SpeciesCount) {
        if ((_world.mask & (_world.mask - 1)) == 0) {
            NSMenuItem* item = [self add:menu title:t(@"Actions and games") code:0 slot:focus checked:NO];
            item.submenu = [self actions:focus];
        } else {
            NSMenu* all = [self submenu:t(@"Actions and games") inMenu:menu];
            for (int k = 0; k < SpeciesCount; k++)
                if (_world.live(k)) {
                    NSMenuItem* item = [self add:all title:titleFor(k, _rtl) code:0 slot:k checked:NO];
                    item.submenu = [self actions:k];
                }
        }
        if (!_world.blocked())
            row(AllSleep, t(@"Sleep all"), NO);
    }
    NSMenu* sizes = [self submenu:t(@"Size") inMenu:menu];
    for (int j = 0; j < 5; j++) {
        NSString* size = [NSString stringWithFormat:t(@"%d pt"), scales[j]];
        [self add:sizes title:size code:ChooseSize + j slot:0 checked:_world.units == scales[j]];
    }
    NSMenu* perf = [self submenu:t(@"Performance") inMenu:menu];
    NSArray<NSString*>* mode = @[ t(@"Ultra Light"), t(@"Balanced"), t(@"Smooth"), t(@"Smooth · 60 fps") ];
    for (int j = 0; j < 4; j++)
        [self add:perf title:mode[j] code:ChooseMode + j slot:0 checked:_world.mode == j];
    NSMenu* options = [self submenu:t(@"Behavior") inMenu:menu];
    auto option = [&](int key, NSString* label, BOOL on) {
        [self add:options title:label code:key slot:0 checked:on];
    };
    option(ToggleSocial, t(@"Automatic play together"), _world.social);
    option(ToggleAvoid, t(@"Keep away from pointer"), _world.avoid);
    option(TogglePin, t(@"Pin in place"), _world.pinned);
    option(ToggleReduce, t(@"Reduce motion"), _world.reduce);
    option(ToggleMomentum, t(@"Glide on release"), _world.momentum);
    NSArray<NSString*>* sensitivity = @[ t(@"Off"), t(@"Normal"), t(@"Sensitive"), t(@"Firm") ];
    option(LevelShake,
           [NSString stringWithFormat:@"%@ · %@", t(@"Shake sensitivity"), sensitivity[_world.shakeLevel]],
           NO);
    [menu addItem:NSMenuItem.separatorItem];
    row(Languages, t(@"العربية"), NO);
    row(ShowAbout, t(@"About TinyPaws"), NO);
    row(StopApp, t(@"Quit TinyPaws"), NO);
}
- (void)choose:(NSMenuItem*)sender {
    int key = int(sender.tag), i = [sender.representedObject intValue];
    double now = stamp();
    if (key == StopApp) {
        [NSApp terminate:nil];
        return;
    }
    if (key == ShowAbout) {
        NSAlert* about = [NSAlert new];
        about.messageText = local(_rtl, @"TinyPaws · 0.5.0-alpha.1");
        about.informativeText = local(_rtl, @"Created & Developed by Murad Adnan Khayoon\nOffline AppKit "
                                            @"preview\nCopyright © 2026 Murad Adnan Khayoon.");
        [about runModal];
        return;
    }
    if (key >= ChoosePace && key < ChoosePace + 3) {
        if (_world.live(i)) {
            _world.setActivity(i, key - ChoosePace);
            [self savePreferences];
        }
        return;
    }
    if (key >= PetMask && key < PetMask + int(SpeciesCount)) {
        _world.mask ^= 1U << (key - PetMask);
        if (_world.live(i))
            _world.pets[i].c.begin(_world.pinned || _world.reduce ? Sit : Idle);
        [_cache removeAllObjects];
    } else if (key >= ChooseSize && key < ChooseSize + 5) {
        _world.units = scales[key - ChooseSize];
        [self screensChanged:nil];
    } else if (key >= ChooseMode && key < ChooseMode + 4)
        _world.mode = key - ChooseMode;
    else if (key >= Languages && key <= StopApp) {
        switch (key) {
        case Languages:
            _rtl = !_rtl;
            for (int k = 0; k <= SpeciesCount; k++)
                if (_views[k])
                    [_views[k] setAccessibilityLabel:k == SpeciesCount ? local(_rtl, @"Toy") : titleFor(k, _rtl)];
            [self savePreferences];
            return;
        case ToggleHide:
            _world.hidden = !_world.hidden;
            break;
        case TogglePause:
            _world.paused = !_world.paused;
            break;
        case TogglePass:
            _pass = !_pass;
            break;
        case ToggleSocial:
            _world.social = !_world.social;
            break;
        case TogglePin:
            _world.pinned = !_world.pinned;
            break;
        case ToggleReduce:
            _world.reduce = !_world.reduce;
            break;
        case ToggleAvoid:
            _world.avoid = !_world.avoid;
            break;
        case LevelShake:
            _world.shakeLevel = (_world.shakeLevel + 1) % 4;
            break;
        case ToggleMomentum:
            _world.momentum = !_world.momentum;
            break;
        case AllSleep:
            _world.cancel(now);
            for (int k = 0; k < SpeciesCount; k++)
                if (_world.live(k))
                    _world.pets[k].c.nap();
            break;
        default:
            return;
        }
    } else {
        _world.command(i, key, now);
        [self refresh];
        return;
    }
    _world.cancel(now);
    if (key != TogglePause && key != ToggleHide && key != AllSleep)
        [self savePreferences];
    [self refresh];
}
@end

// Mac-only archive check. No application loop, windows, user defaults or external input.
static bool bundledImage(NSString* name, int width, int height) {
    @autoreleasepool {
        NSString* file = [NSBundle.mainBundle pathForResource:name ofType:@"png"];
        if (!file)
            return false;
        NSImage* image = [[NSImage alloc] initWithContentsOfFile:file];
        NSImageRep* rep = image.representations.firstObject;
        return image.isValid && rep && rep.pixelsWide == width && rep.pixelsHigh == height && rep.hasAlpha;
    }
}
static int checkBundle() {
    if (![NSBundle.mainBundle.bundleIdentifier isEqual:@"local.tinypaws.preview050"] ||
        ![NSBundle.mainBundle pathForResource:@"TinyPaws" ofType:@"icns"] ||
        !bundledImage(@"Menu", 64, 64))
        return 10;
    if (![local(YES, @"Orange cat") isEqual:@"القط البرتقالي"] ||
        ![local(NO, @"Orange cat") isEqual:@"Orange cat"] ||
        ![local(YES, @"Activity") isEqual:@"النشاط"] || ![local(NO, @"Activity") isEqual:@"Activity"])
        return 11;
    for (int k = 0; k < SpeciesCount; k++) {
        int unit = k == Ginger ? 128 : k == Midnight ? 112 : 96;
        for (int row = 0; row < rows; row++)
            if (!bundledImage([NSString stringWithFormat:@"p%d-%d", k, row], columns * unit, unit))
                return 12;
        if (!bundledImage([NSString stringWithFormat:@"toy%d", k], 864, 72))
            return 13;
    }
    std::puts("PASS Mac bundle identity, icon, menu, localized labels and 150 image strips");
    return 0;
}
int main(int argc, const char* argv[]) {
    @autoreleasepool {
        if (argc == 2 && std::strcmp(argv[1], "--check-bundle") == 0)
            return checkBundle();
        NSApplication* app = NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) TPController* controller = [TPController new];
        app.delegate = controller;
        [app run];
    }
    return 0;
}
