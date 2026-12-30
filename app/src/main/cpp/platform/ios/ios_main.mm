// The iPhone and iPad app: one full-screen view with OpenGL ES 3.0. The game runs on the main thread, once for every
// picture of the screen.
#import <AVFoundation/AVFoundation.h>
#import <OpenGLES/EAGL.h>
#import <OpenGLES/EAGLDrawable.h>
#import <OpenGLES/ES3/gl.h>
#import <QuartzCore/QuartzCore.h>
#import <UIKit/UIKit.h>

#include <time.h>

#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

#include "core/frame_clock.h"
#include "core/log.h"
#include "game/game.h"
#include "platform/ios/ios_host.h"
#include "platform/ios/ios_sound.h"

namespace totoyo {
namespace {

// Everything that lives as long as the app.
struct App {
    IosHost host;
    Game game{host};
    IosSound sound{game.mixer()};
    FrameClock clock;
    std::vector<PointerEvent> events;

    App() { host.useSound(&sound); }
};

}  // namespace
}  // namespace totoyo

@interface TTView : UIView
@end

@implementation TTView
+ (Class)layerClass {
    return [CAEAGLLayer class];
}
@end

@interface TTViewController : UIViewController {
    std::unique_ptr<totoyo::App> _app;
    std::array<UITouch*, 16> _fingers;
    GLuint _framebuffer;
    GLuint _renderbuffer;
    GLint _width;
    GLint _height;
    CGSize _shape;
    int _askedRate;
    BOOL _ready;
    BOOL _active;
}
@property(nonatomic, strong) EAGLContext* context;
@property(nonatomic, strong) CADisplayLink* link;
@end

@implementation TTViewController

- (void)loadView {
    TTView* view = [[TTView alloc] initWithFrame:[UIScreen mainScreen].bounds];
    view.multipleTouchEnabled = YES;
    view.opaque = YES;
    view.backgroundColor = [UIColor colorWithRed:0.04 green:0.07 blue:0.19 alpha:1.0];
    view.contentScaleFactor = [UIScreen mainScreen].nativeScale;
    CAEAGLLayer* layer = (CAEAGLLayer*)view.layer;
    layer.opaque = YES;
    layer.contentsScale = [UIScreen mainScreen].nativeScale;
    layer.drawableProperties = @{kEAGLDrawablePropertyRetainedBacking : @NO, kEAGLDrawablePropertyColorFormat : kEAGLColorFormatRGBA8};
    self.view = view;
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES3];
    if (self.context == nil || ![EAGLContext setCurrentContext:self.context]) {
        LOG_ERROR("This device has no OpenGL ES 3.0");
        return;
    }
    LOG_INFO("OpenGL: %s, %s", reinterpret_cast<const char*>(glGetString(GL_RENDERER)), reinterpret_cast<const char*>(glGetString(GL_VERSION)));
    glGenFramebuffers(1, &_framebuffer);
    glGenRenderbuffers(1, &_renderbuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, _renderbuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, _renderbuffer);
    _app = std::make_unique<totoyo::App>();

    NSNotificationCenter* center = [NSNotificationCenter defaultCenter];
    [center addObserver:self selector:@selector(soundInterrupted:) name:AVAudioSessionInterruptionNotification object:nil];
    [center addObserver:self selector:@selector(soundLost:) name:AVAudioSessionMediaServicesWereResetNotification object:nil];

    self.link = [CADisplayLink displayLinkWithTarget:self selector:@selector(picture:)];
    self.link.paused = YES;
    [self.link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
}

// The view has another size: the pictures get that size too.
- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    const CGSize shape = self.view.bounds.size;
    if (self.context == nil || shape.width <= 0.0 || shape.height <= 0.0 || CGSizeEqualToSize(shape, _shape)) {
        return;
    }
    _shape = shape;
    [EAGLContext setCurrentContext:self.context];
    glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, _renderbuffer);
    [self.context renderbufferStorage:GL_RENDERBUFFER fromDrawable:(CAEAGLLayer*)self.view.layer];
    glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &_width);
    glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &_height);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    LOG_INFO("Screen: %d x %d, status 0x%x", _width, _height, status);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        _width = _height = 0;
    }
}

- (void)picture:(CADisplayLink*)link {
    // For a moment at the start the screen can still stand upright.
    if (!_active || !_app || _width <= _height) {
        return;
    }
    [EAGLContext setCurrentContext:self.context];
    glBindFramebuffer(GL_FRAMEBUFFER, _framebuffer);
    if (!_ready) {
        _ready = _app->game.createGpu();
        if (!_ready) {
            LOG_ERROR("The game could not prepare its pictures");
            link.paused = YES;
            [self tellProblem];
            return;
        }
        _app->clock.reset();
    }
    const int rate = _app->game.fpsLimit();
    if (rate != _askedRate) {
        _askedRate = rate;
        [self useFrameRate:rate];
    }
    _app->sound.keepAlive();
    const UIEdgeInsets covered = self.view.safeAreaInsets;
    const CGFloat scale = _width / self.view.bounds.size.width;
    totoyo::ScreenSize screen;
    screen.width = _width;
    screen.height = _height;
    screen.cutLeft = static_cast<int>(std::lround(covered.left * scale));
    screen.cutRight = static_cast<int>(std::lround(covered.right * scale));
    const int64_t now = static_cast<int64_t>(clock_gettime_nsec_np(CLOCK_UPTIME_RAW));
    _app->game.frame(_app->clock.tick(now), screen, _app->events, _framebuffer);
    _app->events.clear();
    glBindRenderbuffer(GL_RENDERBUFFER, _renderbuffer);
    [self.context presentRenderbuffer:GL_RENDERBUFFER];
}

- (void)useFrameRate:(int)rate {
    // Phones with 120 pictures need a wish, or they stay at 60.
    const float most = static_cast<float>(rate);
    self.link.preferredFrameRateRange = CAFrameRateRangeMake(std::fmin(30.0f, most), most, most);
}

- (void)tellProblem {
    UIAlertController* box = [UIAlertController alertControllerWithTitle:@"ToToYo"
                                                                 message:@"The graphics do not start on this device. Please send the file totoyo-log.txt from the app Files."
                                                          preferredStyle:UIAlertControllerStyleAlert];
    [box addAction:[UIAlertAction actionWithTitle:@"OK" style:UIAlertActionStyleDefault handler:nil]];
    [self presentViewController:box animated:YES completion:nil];
}

// ---------------------------------------------------------------- Fingers

- (void)add:(NSSet<UITouch*>*)touches as:(totoyo::PointerEvent::Type)type {
    if (!_app || self.view.bounds.size.width <= 0.0) {
        return;
    }
    const CGFloat scale = _width / self.view.bounds.size.width;
    for (UITouch* touch in touches) {
        // iOS uses the same object for a finger until it is lifted.
        int number = -1;
        for (int i = 0; i < static_cast<int>(_fingers.size()); ++i) {
            if (_fingers[static_cast<std::size_t>(i)] == touch) {
                number = i;
            }
        }
        for (int i = 0; i < static_cast<int>(_fingers.size()) && number < 0 && type == totoyo::PointerEvent::Type::kDown; ++i) {
            if (_fingers[static_cast<std::size_t>(i)] == nil) {
                number = i;
                _fingers[static_cast<std::size_t>(i)] = touch;
            }
        }
        if (number < 0) {
            continue;
        }
        const CGPoint at = [touch locationInView:self.view];
        _app->events.push_back({type, number, {static_cast<float>(at.x * scale), static_cast<float>(at.y * scale)}});
        if (type == totoyo::PointerEvent::Type::kUp) {
            _fingers[static_cast<std::size_t>(number)] = nil;
        }
    }
}

- (void)liftAll {
    _fingers.fill(nil);
    if (_app) {
        _app->events.push_back({totoyo::PointerEvent::Type::kCancel, 0, {}});
    }
}

- (void)touchesBegan:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self add:touches as:totoyo::PointerEvent::Type::kDown];
}
- (void)touchesMoved:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self add:touches as:totoyo::PointerEvent::Type::kMove];
}
- (void)touchesEnded:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self add:touches as:totoyo::PointerEvent::Type::kUp];
}
- (void)touchesCancelled:(NSSet<UITouch*>*)touches withEvent:(UIEvent*)event {
    [self liftAll];
}

// ---------------------------------------------------------------- The app comes and goes

- (void)resume {
    if (!_app || _active) {
        return;
    }
    _active = YES;
    _app->host.resumeMic();
    _app->sound.start();
    _app->clock.reset();
    _askedRate = 0;
    self.link.paused = NO;
}

// iOS ends an app that draws in the background, so the last command is finished here.
- (void)pause {
    if (!_app || !_active) {
        return;
    }
    _active = NO;
    self.link.paused = YES;
    [self liftAll];
    _app->game.paused();
    _app->sound.stop();
    _app->host.pauseMic();
    [EAGLContext setCurrentContext:self.context];
    glFinish();
}

- (void)shown {
    if (_app) {
        _app->host.shown();
    }
}

- (void)hidden {
    if (_app) {
        _app->host.hidden();
    }
}

- (void)soundInterrupted:(NSNotification*)note {
    NSNumber* kind = note.userInfo[AVAudioSessionInterruptionTypeKey];
    const BOOL over = kind.unsignedIntegerValue == AVAudioSessionInterruptionTypeEnded;
    dispatch_async(dispatch_get_main_queue(), ^{
        if (over && self->_app) {
            self->_app->sound.interrupted();
        }
    });
}

- (void)soundLost:(NSNotification*)note {
    dispatch_async(dispatch_get_main_queue(), ^{
        if (self->_app) {
            self->_app->sound.interrupted();
        }
    });
}

// ---------------------------------------------------------------- How it is shown

- (BOOL)prefersStatusBarHidden {
    return YES;
}
// The first swipe at an edge belongs to the game, the second one to iOS.
- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
    return UIRectEdgeAll;
}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations {
    return UIInterfaceOrientationMaskLandscape;
}

@end

@interface TTAppDelegate : UIResponder <UIApplicationDelegate>
@property(nonatomic, strong) UIWindow* window;
@property(nonatomic, strong) TTViewController* controller;
@end

@implementation TTAppDelegate

- (BOOL)application:(UIApplication*)application didFinishLaunchingWithOptions:(NSDictionary*)options {
    application.idleTimerDisabled = YES;
    self.controller = [[TTViewController alloc] init];
    self.window = [[UIWindow alloc] initWithFrame:[UIScreen mainScreen].bounds];
    self.window.rootViewController = self.controller;
    [self.window makeKeyAndVisible];
    [self.controller shown];
    return YES;
}
- (void)applicationDidBecomeActive:(UIApplication*)application {
    [self.controller resume];
}
- (void)applicationWillResignActive:(UIApplication*)application {
    [self.controller pause];
}
- (void)applicationWillEnterForeground:(UIApplication*)application {
    [self.controller shown];
}
- (void)applicationDidEnterBackground:(UIApplication*)application {
    [self.controller hidden];
}

@end

int main(int argc, char* argv[]) {
    @autoreleasepool {
        // What goes wrong is written into a file that the player finds in the app Files and can send.
        NSString* folder = NSSearchPathForDirectoriesInDomains(NSDocumentDirectory, NSUserDomainMask, YES).firstObject;
        NSString* log = [folder stringByAppendingPathComponent:@"totoyo-log.txt"];
        // The one of the last start is kept too: that is where a crash can be seen.
        NSString* before = [folder stringByAppendingPathComponent:@"totoyo-log-before.txt"];
        std::rename(log.fileSystemRepresentation, before.fileSystemRepresentation);
        if (std::freopen(log.fileSystemRepresentation, "w", stderr) != nullptr) {
            std::setvbuf(stderr, nullptr, _IOLBF, 4096);
        }
        LOG_INFO("ToToYo " TOTOYO_VERSION " on iOS %s", [UIDevice currentDevice].systemVersion.UTF8String);
        return UIApplicationMain(argc, argv, nil, NSStringFromClass([TTAppDelegate class]));
    }
}
