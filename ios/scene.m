#import <UIKit/UIKit.h>
#include "WishesTrace.h"
static void traceBegin(void) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSString *dir=[NSHomeDirectory() stringByAppendingPathComponent:@"Documents/Diagnostics"];
        wishes_trace_start(dir.fileSystemRepresentation, [NSBundle.mainBundle.infoDictionary[@"CFBundleVersion"] UTF8String]);
        wishes_trace("iOS %s",UIDevice.currentDevice.systemVersion.UTF8String);
        [NSNotificationCenter.defaultCenter addObserverForName:UIApplicationDidReceiveMemoryWarningNotification object:nil queue:nil usingBlock:^(NSNotification *note){
            wishes_trace("memory warning");
        }];
    });
}
extern void wishes_choose(UIWindow *,void (^)(void));
extern void wishes_flush_history(void);
static UIWindow *gameWindow;
UIWindow *WishesGameWindow(void) { return gameWindow; }

@interface WishesScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic,strong) UIWindow *window;
@end
@implementation WishesScene
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)options {
    traceBegin();
    wishes_trace("scene connect");
    if (!gameWindow) {
        gameWindow = [[UIWindow alloc] initWithWindowScene:(UIWindowScene *)scene];
        gameWindow.rootViewController = [[[UIViewController alloc] init] autorelease];
    } else {
        gameWindow.windowScene = (UIWindowScene *)scene;
    }
    self.window = gameWindow;
    [gameWindow makeKeyAndVisible];
}
- (void)sceneDidEnterBackground:(UIScene *)scene { wishes_trace("background"); wishes_flush_history(); }
- (void)sceneWillResignActive:(UIScene *)scene { wishes_trace("inactive"); }
- (void)sceneDidDisconnect:(UIScene *)scene { wishes_trace("disconnected"); }
- (void)sceneDidBecomeActive:(UIScene *)scene {
    wishes_trace("active");
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        wishes_choose(gameWindow, ^{
        [UIApplication.sharedApplication.delegate performSelector:@selector(postFinishLaunch)
                                                      withObject:nil afterDelay:0];
        });
    });
}
@end

#include "SDL.h"
#import <QuartzCore/CAMetalLayer.h>

// A UIKit rotation can finish after SDL has already processed its resize.
// Match the drawable to the current view before SDL acquires a backbuffer.
void wishes_sync_drawable(SDL_Renderer *renderer)
{
    CAMetalLayer *layer = (CAMetalLayer *)SDL_RenderGetMetalLayer(renderer);
    if (!layer) return;
    UIView *view = (UIView *)layer.delegate;
    if ([view isKindOfClass:UIView.class] && view.window == gameWindow && view.superview) {
        CGRect target = view.superview.bounds;
        if (!CGRectIsEmpty(target) && !CGRectEqualToRect(view.frame, target)) {
            [UIView performWithoutAnimation:^{
                view.frame = target;
                [view layoutIfNeeded];
            }];
        }
    }
    CGSize size = layer.bounds.size;
    size.width = round(size.width * layer.contentsScale);
    size.height = round(size.height * layer.contentsScale);
    if (size.width > 0 && size.height > 0 && !CGSizeEqualToSize(layer.drawableSize, size))
        layer.drawableSize = size;
}

/* Opt-in device regression test. No scene requests during ordinary play. */
void wishes_rotation_check(SDL_Renderer *renderer, int width, int height, SDL_Rect view)
{
    static int enabled = -1, step;
    static Uint64 next = 3000;
    if (enabled < 0)
        enabled = [NSProcessInfo.processInfo.arguments containsObject:@"rotationcheck"];
    if (!enabled || step > 5 || SDL_GetTicks64() < next) return;
    UIWindowScene *scene = (UIWindowScene *)UIApplication.sharedApplication.connectedScenes.anyObject;
    if (![scene isKindOfClass:[UIWindowScene class]]) return;
    static const UIInterfaceOrientationMask masks[] = {
        UIInterfaceOrientationMaskLandscapeRight, UIInterfaceOrientationMaskPortrait,
        UIInterfaceOrientationMaskLandscapeLeft, UIInterfaceOrientationMaskPortrait,
        UIInterfaceOrientationMaskLandscapeRight
    };
    if (step) {
        SDL_RendererInfo info;
        SDL_GetRendererInfo(renderer,&info);
        CAMetalLayer *layer = (CAMetalLayer *)SDL_RenderGetMetalLayer(renderer);
        UIView *v=(UIView *)layer.delegate;
        fprintf(stderr, "owner %s, bounds %s, parent %s, window %s, own scene %s, key %d\n",
            NSStringFromClass(v.class).UTF8String, NSStringFromCGRect(v.frame).UTF8String,
            NSStringFromCGRect(v.superview.bounds).UTF8String, NSStringFromCGRect(v.window.bounds).UTF8String,
            NSStringFromCGRect(v.window.windowScene.coordinateSpace.bounds).UTF8String, v.window.isKeyWindow);
        fprintf(stderr,"geometry %s scene %s window %s layer %s scale %.2f\n",info.name,
            NSStringFromCGSize(scene.coordinateSpace.bounds.size).UTF8String,
            NSStringFromCGSize(scene.keyWindow.bounds.size).UTF8String,
            NSStringFromCGSize(layer.bounds.size).UTF8String,layer.contentsScale);
        fprintf(stderr,"rotation %d orientation %ld output %d %d view %d %d %d %d\n",
            step,(long)scene.interfaceOrientation,width,height,view.x,view.y,view.w,view.h);
        SDL_Surface *shot = SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_ARGB8888);
        if (shot) {
            SDL_RenderSetViewport(renderer, NULL);
            char path[80];
            snprintf(path,sizeof(path),"Test/rotation-%d.bmp",step);
            if (SDL_RenderReadPixels(renderer,NULL,shot->format->format,shot->pixels,shot->pitch)==0)
                SDL_SaveBMP(shot,path);
            SDL_FreeSurface(shot);
        }
    }
    int index = step;
    if (index < 5) {
        dispatch_async(dispatch_get_main_queue(), ^{
        UIWindowSceneGeometryPreferencesIOS *prefs =
            [[UIWindowSceneGeometryPreferencesIOS alloc] initWithInterfaceOrientations:masks[index]];
        [scene requestGeometryUpdateWithPreferences:prefs errorHandler:^(NSError *error) {
            fprintf(stderr, "rotation error %s\n",error.localizedDescription.UTF8String);
        }];
        [prefs release];
        });
    }
    ++step;
    next=SDL_GetTicks64()+1300;
}
