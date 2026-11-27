#import <AppKit/AppKit.h>
#include <QWindow>

void configurePetPanel(QWindow *window) {
    NSView *view = (__bridge NSView *)reinterpret_cast<void *>(window->winId());
    NSWindow *panel = view.window;
    panel.hidesOnDeactivate = NO;
    panel.hasShadow = NO;
    panel.collectionBehavior =
        NSWindowCollectionBehaviorCanJoinAllSpaces | NSWindowCollectionBehaviorFullScreenNone;
}

#include "yard.h"
#include <QPointer>

std::unique_ptr<QObject> observeSession(Yard &yard) {
    auto observer = std::make_unique<QObject>();
    NSNotificationCenter *center = NSWorkspace.sharedWorkspace.notificationCenter;
    auto listen = [&](NSNotificationName name, Yard::PauseSource source, bool pause) {
        QPointer<Yard> guarded(&yard);
        id token = [center addObserverForName:name
                                       object:nil
                                        queue:NSOperationQueue.mainQueue
                                   usingBlock:^(NSNotification *) {
                                     if (guarded)
                                         guarded->setSuspended(pause, source);
                                   }];
        QObject::connect(observer.get(), &QObject::destroyed, [center, token] { [center removeObserver:token]; });
    };
    listen(NSWorkspaceWillSleepNotification, Yard::PauseSource::Power, true);
    listen(NSWorkspaceDidWakeNotification, Yard::PauseSource::Power, false);
    listen(NSWorkspaceScreensDidSleepNotification, Yard::PauseSource::Screen, true);
    listen(NSWorkspaceScreensDidWakeNotification, Yard::PauseSource::Screen, false);
    listen(NSWorkspaceSessionDidResignActiveNotification, Yard::PauseSource::Session, true);
    listen(NSWorkspaceSessionDidBecomeActiveNotification, Yard::PauseSource::Session, false);
    return observer;
}

// LSUIElement keeps both the adoption window and the pet out of the Dock.
void focusAdoptionWindow() {
    if (@available(macOS 14.0, *))
        [NSApp activate];
    else
        [NSApp activateIgnoringOtherApps:YES];
}
