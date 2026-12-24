#import <UIKit/UIKit.h>
#import <QuartzCore/QuartzCore.h>
#import <objc/runtime.h>
#import <objc/message.h>

static char StateKey;
static char ButtonKey;
static char HostKey;
static char ControlsVisibleKey;
static Class PlayerClass;
static Class ControlsClass;

@interface YTMirrorTransform : NSObject
@property CATransform3D original;
@property CATransform3D applied;
@end
@implementation YTMirrorTransform
@end

@interface YTMirrorState : NSObject
@property (nonatomic, strong) NSMapTable<CALayer *, YTMirrorTransform *> *transforms;
@end
@implementation YTMirrorState
@end

static void SetSurfaceTransform(CALayer *surface, CATransform3D transform) {
    [CATransaction begin];
    [CATransaction setDisableActions:YES];
    surface.transform = transform;
    [CATransaction commit];
}

static void CollectRenderers(UIView *view, NSMutableArray<CALayer *> *layers) {
    if ([view isKindOfClass:ControlsClass] ||
        [NSStringFromClass(view.class) isEqualToString:@"YTMainAppVideoPlayerOverlayView"]) return;
    NSString *name = NSStringFromClass(view.class);
    BOOL renderer = [name isEqualToString:@"MLHAMSBDLSampleBufferRenderingView"] ||
                    [name isEqualToString:@"MLHAMIOSurfaceMainThreadRenderingView"];
    if (renderer && !CGRectIsEmpty(view.bounds)) {
        [layers addObject:view.layer];
        return;
    }
    for (UIView *child in view.subviews) CollectRenderers(child, layers);
}

static NSArray<CALayer *> *VideoRenderers(UIView *player) {
    NSMutableArray<CALayer *> *layers = [NSMutableArray array];
    for (UIView *container in player.subviews) CollectRenderers(container, layers);
    return layers;
}

static void UpdateRenderers(YTMirrorState *state, NSArray<CALayer *> *renderers) {
    for (CALayer *layer in state.transforms.keyEnumerator.allObjects) {
        if ([renderers containsObject:layer]) continue;
        YTMirrorTransform *transform = [state.transforms objectForKey:layer];
        if (CATransform3DEqualToTransform(layer.transform, transform.applied)) {
            SetSurfaceTransform(layer, transform.original);
        }
        [state.transforms removeObjectForKey:layer];
    }

    for (CALayer *layer in renderers) {
        CATransform3D current = layer.transform;
        YTMirrorTransform *transform = [state.transforms objectForKey:layer];
        if (!transform) {
            transform = [YTMirrorTransform new];
            transform.original = current;
            [state.transforms setObject:transform forKey:layer];
        } else if (!CATransform3DEqualToTransform(current, transform.applied)) {
            transform.original = current;
        }

        CATransform3D reflection = CATransform3DMakeScale(-1, 1, 1);
        reflection.m41 = (1 - 2 * layer.anchorPoint.x) * CGRectGetWidth(layer.bounds);
        transform.applied = CATransform3DConcat(reflection, transform.original);
        if (!CATransform3DEqualToTransform(current, transform.applied)) {
            SetSurfaceTransform(layer, transform.applied);
        }
    }
}

static UIView *FindPlayer(UIView *view) {
    for (UIView *ancestor = view.superview; ancestor; ancestor = ancestor.superview) {
        if ([ancestor isKindOfClass:PlayerClass]) return ancestor;
    }
    return nil;
}

static void SetButtonIcon(UIButton *button, NSString *symbolName, UIColor *color) {
    static char IconColorKey, IconSymbolKey;
    UIColor *currentColor = objc_getAssociatedObject(button, &IconColorKey);
    NSString *currentSymbol = objc_getAssociatedObject(button, &IconSymbolKey);
    if ([currentColor isEqual:color] && [currentSymbol isEqualToString:symbolName]) return;

    UIImageSymbolConfiguration *configuration =
        [UIImageSymbolConfiguration configurationWithPointSize:22 weight:UIImageSymbolWeightMedium];
    UIImage *icon = [UIImage systemImageNamed:symbolName withConfiguration:configuration];
    [button setPreferredSymbolConfiguration:configuration forImageInState:UIControlStateNormal];
    [button setImage:[icon imageWithTintColor:color renderingMode:UIImageRenderingModeAlwaysOriginal]
            forState:UIControlStateNormal];
    objc_setAssociatedObject(button, &IconColorKey, color, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(button, &IconSymbolKey, symbolName, OBJC_ASSOCIATION_COPY_NONATOMIC);
}

static void SetButtonState(UIButton *button, BOOL enabled, BOOL remembered) {
    NSString *symbolName = enabled ? @"arrow.left.and.right.square.fill" : @"arrow.left.and.right.square";
    SetButtonIcon(button, symbolName, remembered ? UIColor.systemYellowColor : UIColor.whiteColor);

    NSString *value = enabled ? @"已开启" : @"已关闭";
    if (remembered) value = enabled ? @"已开启，已记住镜像偏好" : @"本次已关闭，已记住镜像偏好";
    if (![button.accessibilityValue isEqualToString:value]) button.accessibilityValue = value;
}

@interface YTMirrorSession : NSObject
@property (nonatomic, copy) NSString *videoID;
@property BOOL enabled;
@property BOOL live;
@end
@implementation YTMirrorSession
@end

@interface YTMirrorBinding : NSObject
@property (nonatomic, weak) UIView *player;
@property (nonatomic, weak) UIViewController *controller;
@property (nonatomic, weak) UIViewController *shortsRoot;
@property (nonatomic, weak) UIButton *button;
@end
@implementation YTMirrorBinding
@end

static char SessionKey, BindingKey, LiveVideoKey, PlayerViewKey, ContextKey;
static char PreviewHostsKey, PreviewBindingKey, PreviewStateKey, FloatingParentKey;
static Class FloatingPlayerClass;
static Class PlayerControllerClass, ShortsContainerClass, ShortsPageCellClass, ShortsPageRootClass;

static Method TypedGetter(id object, SEL selector, char expected) {
    Method method = object ? class_getInstanceMethod(object_getClass(object), selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 2) return NULL;
    char type[16];
    method_getReturnType(method, type, sizeof(type));
    return (type[0] == expected || (expected == 'B' && type[0] == 'c')) ? method : NULL;
}

static id Get(id object, NSString *name) {
    SEL selector = NSSelectorFromString(name);
    if (!TypedGetter(object, selector, '@')) return nil;
    @try { return ((id (*)(id, SEL))objc_msgSend)(object, selector); }
    @catch (__unused NSException *error) { return nil; }
}

static BOOL Yes(id object, NSString *name) {
    SEL selector = NSSelectorFromString(name);
    if (!TypedGetter(object, selector, 'B')) return NO;
    @try { return ((BOOL (*)(id, SEL))objc_msgSend)(object, selector); }
    @catch (__unused NSException *error) { return NO; }
}

static NSString *VideoID(id value) {
    return [value isKindOfClass:NSString.class] && [value length] ? value : nil;
}

static NSString *const RememberedVideosKey = @"YTMirror.Preference.RememberedVideoIDs";

static NSMutableSet<NSString *> *RememberedVideos(void) {
    static NSMutableSet<NSString *> *videos;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        videos = [NSMutableSet set];
        for (id value in [NSUserDefaults.standardUserDefaults arrayForKey:RememberedVideosKey]) {
            NSString *identifier = VideoID(value);
            if (identifier) [videos addObject:identifier];
        }
    });
    return videos;
}

static BOOL IsVideoRemembered(NSString *identifier) {
    return identifier && [RememberedVideos() containsObject:identifier];
}

#include "MemoryStore.inc"

static NSString *CurrentVideo(UIViewController *controller) {
    return VideoID(Get(controller, @"currentVideoID")) ?:
           VideoID(Get(controller, @"contentVideoID"));
}

static BOOL IsShortsRoot(UIViewController *controller) {
    return [NSStringFromClass(controller.class) containsString:@"ReelWatchRootViewController"] ||
        TypedGetter(controller, NSSelectorFromString(@"activeReelPlaybackVideoID"), '@') != NULL;
}

static UIViewController *ShortsRoot(UIViewController *controller) {
    for (UIViewController *parent = controller; parent; parent = parent.parentViewController) {
        if (IsShortsRoot(parent)) return parent;
    }
    return nil;
}

static UIViewController *ShortsRootForView(UIView *view) {
    for (UIResponder *item = view; item; item = item.nextResponder) {
        if (![item isKindOfClass:UIViewController.class]) continue;
        UIViewController *root = ShortsRoot((UIViewController *)item);
        if (root) return root;
    }
    return nil;
}

static UIViewController *ControllerForPlayer(UIView *player) {
    id delegate = Get(player, @"playerViewDelegate");
    if ([delegate isKindOfClass:PlayerControllerClass]) return delegate;
    for (UIResponder *item = player; item; item = item.nextResponder) {
        if ([item isKindOfClass:PlayerControllerClass]) return (UIViewController *)item;
    }
    YTMirrorBinding *context = objc_getAssociatedObject(player, &ContextKey);
    return context.controller;
}

static void BindPlayback(UIView *player, UIViewController *controller, UIViewController *root) {
    if (!player || !controller) return;
    YTMirrorBinding *context = objc_getAssociatedObject(player, &ContextKey);
    if (!context) {
        context = [YTMirrorBinding new];
        objc_setAssociatedObject(player, &ContextKey, context, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    context.controller = controller;
    if (root) context.shortsRoot = root;
}

static BOOL LivePayload(id payload, NSString *videoID) {
    if (!payload) return NO;
    id response = Get(payload, @"playerResponse") ?: payload;
    id details = Get(response, @"videoDetails");
    NSString *reported = VideoID(Get(details, @"videoId")) ?: VideoID(Get(details, @"videoID"));
    if (reported && ![reported isEqualToString:videoID]) return NO;
    return Yes(payload, @"isLivePlayback") || Yes(response, @"isLivePlayback") ||
           Yes(Get(response, @"streamingData"), @"isLivePlayback") || Yes(details, @"isLive");
}

static UIView *FindPlayerBelow(UIView *view) {
    if ([view isKindOfClass:PlayerClass]) return view;
    for (UIView *child in view.subviews.reverseObjectEnumerator) {
        UIView *player = FindPlayerBelow(child);
        if (player) return player;
    }
    return nil;
}

static UIView *ControllerPlayer(UIViewController *controller) {
    YTMirrorBinding *reference = objc_getAssociatedObject(controller, &PlayerViewKey);
    UIView *current = FindPlayerBelow(controller.viewIfLoaded);
    return current ?: reference.player;
}

static UIViewController *PlaybackShortsRoot(UIView *player, UIViewController *controller) {
    YTMirrorBinding *context = objc_getAssociatedObject(player, &ContextKey);
    return ShortsRoot(controller) ?: ShortsRootForView(player) ?: context.shortsRoot;
}

static NSString *SessionVideo(UIViewController *controller, UIViewController *root) {
    NSString *current = CurrentVideo(controller);
    NSString *activeShort = VideoID(Get(root, @"activeReelPlaybackVideoID"));
    // A loaded item can get layout callbacks before it becomes the active Short.
    if (activeShort && current && ![activeShort isEqualToString:current]) return nil;
    return activeShort ?: current;
}

static YTMirrorSession *ResolveSession(UIView *player, UIViewController *controller) {
    if (!controller) return nil;
    UIViewController *root = PlaybackShortsRoot(player, controller);
    NSString *identifier = SessionVideo(controller, root);
    if (!identifier) return nil;

    UIViewController *owner = root ?: controller;
    YTMirrorSession *state = objc_getAssociatedObject(owner, &SessionKey);
    if (![state.videoID isEqualToString:identifier]) {
        state = [YTMirrorSession new];
        state.videoID = identifier;
        state.enabled = IsVideoRemembered(identifier);
        objc_setAssociatedObject(owner, &SessionKey, state, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }

    id video = Get(controller, @"activeVideo");
    if (Yes(controller, @"isLivePlayback") || Yes(video, @"isLive") || Yes(video, @"isPeggedToLive") ||
        [objc_getAssociatedObject(controller, &LiveVideoKey) isEqual:identifier] ||
        LivePayload(Get(controller, @"contentPlayerResponse"), identifier) ||
        LivePayload(Get(controller, @"playerResponse"), identifier)) {
        state.live = YES;
        state.enabled = NO;
    }
    return state;
}

static void UpdatePreview(UIView *host, YTMirrorSession *session) {
    YTMirrorState *rendering = objc_getAssociatedObject(host, &PreviewStateKey);
    if (!session.enabled || session.live || !host.window) {
        if (rendering) {
            UpdateRenderers(rendering, @[]);
            objc_setAssociatedObject(host, &PreviewStateKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        return;
    }

    NSMutableArray<CALayer *> *pictures = [NSMutableArray array];
    for (UIView *child in host.subviews) {
        if ([child isKindOfClass:UIImageView.class] && !CGRectIsEmpty(child.bounds)) {
            [pictures addObject:child.layer];
        }
    }
    if (!rendering && pictures.count) {
        rendering = [YTMirrorState new];
        rendering.transforms = [NSMapTable weakToStrongObjectsMapTable];
        objc_setAssociatedObject(host, &PreviewStateKey, rendering, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (rendering) UpdateRenderers(rendering, pictures);
}

static void UpdatePlayerPreviews(UIView *player, YTMirrorSession *session) {
    NSHashTable<UIView *> *hosts = objc_getAssociatedObject(player, &PreviewHostsKey);
    for (UIView *host in hosts) UpdatePreview(host, session);
}

// Keep only a weak reference to each actual button. Updating a preference
// never calls ResolveSession, changes enabled, or touches the video layers.
static NSMapTable<UIButton *, YTMirrorSession *> *MirrorBadgeSessions(void) {
    static NSMapTable *map;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ map = [NSMapTable weakToStrongObjectsMapTable]; });
    return map;
}

static void MirrorSyncMemoryBadges(void) {
    for (UIButton *button in MirrorBadgeSessions().keyEnumerator.allObjects) {
        YTMirrorSession *session = [MirrorBadgeSessions() objectForKey:button];
        if (session) SetButtonState(button, session.enabled && !session.live,
                                    !session.live && IsVideoRemembered(session.videoID));
    }
}

static YTMirrorSession *RefreshPlayer(UIView *player, UIButton *button, NSArray<CALayer *> *knownRenderers) {
    if (!player) return nil;
    UIViewController *controller = ControllerForPlayer(player);
    YTMirrorSession *session = ResolveSession(player, controller);
    YTMirrorState *rendering = objc_getAssociatedObject(player, &StateKey);
    if (controller) {
        BindPlayback(player, controller, ShortsRoot(controller));
        YTMirrorBinding *reference = objc_getAssociatedObject(controller, &PlayerViewKey);
        if (!reference) {
            reference = [YTMirrorBinding new];
            objc_setAssociatedObject(controller, &PlayerViewKey, reference, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        reference.player = player;
    }
    if (session.enabled && !session.live && !rendering) {
        rendering = [YTMirrorState new];
        rendering.transforms = [NSMapTable weakToStrongObjectsMapTable];
        objc_setAssociatedObject(player, &StateKey, rendering, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (rendering) {
        NSArray<CALayer *> *renderers = session.enabled && !session.live
            ? (knownRenderers ?: VideoRenderers(player)) : @[];
        UpdateRenderers(rendering, renderers);
    }
    UpdatePlayerPreviews(player, session);
    if (button) {
        BOOL shortsButton = [button.accessibilityIdentifier isEqualToString:@"YTMirror.ShortsButton"];
        if (shortsButton) {
            YTMirrorBinding *buttonBinding = objc_getAssociatedObject(button, &BindingKey);
            if (buttonBinding.player != player || !button.window) return session;
        }
        button.hidden = session.live || (!shortsButton && !session);
        if (shortsButton) button.enabled = session && !session.live;
        if (session) [MirrorBadgeSessions() setObject:session forKey:button];
        else [MirrorBadgeSessions() removeObjectForKey:button];
        SetButtonState(button, session.enabled && !session.live,
                       !session.live && IsVideoRemembered(session.videoID));
        YTMirrorBinding *binding = objc_getAssociatedObject(player, &BindingKey);
        if (!binding) {
            binding = [YTMirrorBinding new];
            objc_setAssociatedObject(player, &BindingKey, binding, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        binding.button = button;
    }
    return session;
}

static void RefreshBoundPlayer(UIView *player) {
    if (player) {
        YTMirrorBinding *binding = objc_getAssociatedObject(player, &BindingKey);
        if (binding || objc_getAssociatedObject(player, &StateKey)) RefreshPlayer(player, binding.button, nil);
    }
}


static UIView *PlayerForButton(UIButton *button) {
    if (!button.window || button.hidden || !button.enabled) return nil;
    YTMirrorBinding *binding = objc_getAssociatedObject(button, &BindingKey);
    UIView *player = binding.player ?: FindPlayer(button);
    if ([button.accessibilityIdentifier isEqualToString:@"YTMirror.ShortsButton"]) {
        UIView *host = button.superview;
        while (host.superview && ![host isKindOfClass:ShortsContainerClass]) host = host.superview;
        if (![player isDescendantOfView:host]) return nil;
    }
    return player;
}

@interface YTMirrorButtonTarget : NSObject
- (void)toggleMirror:(UIButton *)button;
- (void)keepControlsVisible:(UIButton *)button;
- (void)handleRememberPress:(UILongPressGestureRecognizer *)recognizer;
- (BOOL)toggleRememberedMirror:(UIButton *)button;
@end

@implementation YTMirrorButtonTarget
- (void)keepControlsVisible:(UIButton *)button {
    Class controller = NSClassFromString(@"YTMainAppVideoPlayerOverlayViewController");
    SEL reset = NSSelectorFromString(@"resetAutoHideTimer");
    for (UIResponder *responder = button.nextResponder; responder; responder = responder.nextResponder) {
        if ([responder isKindOfClass:controller] && [responder respondsToSelector:reset]) {
            ((void (*)(id, SEL))objc_msgSend)(responder, reset);
            return;
        }
    }
}

- (void)toggleMirror:(UIButton *)button {
    UIView *player = PlayerForButton(button);
    YTMirrorSession *state = RefreshPlayer(player, button, nil);
    if (!state || state.live) return;
    NSArray<CALayer *> *renderers = state.enabled ? nil : VideoRenderers(player);
    if (!state.enabled && renderers.count == 0) {
        SetButtonIcon(button, @"arrow.left.and.right", UIColor.systemRedColor);
        button.accessibilityValue = @"未找到视频渲染视图";
        UIAccessibilityPostNotification(UIAccessibilityAnnouncementNotification, @"当前视频画面暂不可镜像");
        return;
    }
    state.enabled = !state.enabled;
    RefreshPlayer(player, button, renderers);
}

- (void)handleRememberPress:(UILongPressGestureRecognizer *)recognizer {
    if (recognizer.state != UIGestureRecognizerStateBegan) return;
    [self toggleRememberedMirror:(UIButton *)recognizer.view];
}

- (BOOL)toggleRememberedMirror:(UIButton *)button {
    UIView *player = PlayerForButton(button);
    YTMirrorSession *state = RefreshPlayer(player, button, nil);
    if (!state.videoID || state.live) return NO;

    BOOL remember = !IsVideoRemembered(state.videoID);
    if (remember) {
        NSDictionary *fields = MirrorInfoAtSave(ControllerForPlayer(player), player, state.videoID);
        MirrorRemember(state.videoID, fields);
    } else {
        MirrorForget(@[state.videoID]);
    }

    // Preserve the established player long-press semantics.
    state.enabled = remember;
    RefreshPlayer(player, button, nil);
    MirrorSyncMemoryBadges();
    return YES;
}
@end

static UIButton *CreateMirrorButton(BOOL shorts) {
    static YTMirrorButtonTarget *target;
    if (!target) target = [YTMirrorButtonTarget new];

    UIButton *button = [UIButton buttonWithType:UIButtonTypeSystem];
    button.accessibilityIdentifier = shorts ? @"YTMirror.ShortsButton" : @"YTMirror.PlayerButton";
    button.accessibilityLabel = @"左右镜像";
    [button addTarget:target action:@selector(toggleMirror:) forControlEvents:UIControlEventTouchUpInside];
    if (!shorts) {
        [button addTarget:target action:@selector(keepControlsVisible:) forControlEvents:UIControlEventTouchDown];
    }

    UILongPressGestureRecognizer *press = [[UILongPressGestureRecognizer alloc]
        initWithTarget:target action:@selector(handleRememberPress:)];
    press.cancelsTouchesInView = YES;
    [button addGestureRecognizer:press];

    __weak UIButton *weakButton = button;
    UIAccessibilityCustomAction *remember = [[UIAccessibilityCustomAction alloc]
        initWithName:@"切换镜像偏好记忆" actionHandler:^BOOL(__unused UIAccessibilityCustomAction *action) {
            return [target toggleRememberedMirror:weakButton];
        }];
    button.accessibilityCustomActions = @[remember];
    return button;
}

static BOOL ControlsAreVisible(UIView *controls) {
    for (UIView *view = controls; view; view = view.superview) {
        NSNumber *state = objc_getAssociatedObject(view, &ControlsVisibleKey);
        if (state) return state.boolValue;
    }
    return YES;
}

static void SetHostVisible(UIView *host, BOOL visible) {
    if (!host) return;
    CGFloat opacity = visible ? 1 : 0;
    if (host.userInteractionEnabled != visible) host.userInteractionEnabled = visible;
    if (host.accessibilityElementsHidden == visible) host.accessibilityElementsHidden = !visible;
    if (host.alpha == opacity) return;

    NSTimeInterval duration = UIView.inheritedAnimationDuration;
    if (duration <= 0 || duration > 1) duration = 0.20;
    [UIView animateWithDuration:duration
                          delay:0
                        options:UIViewAnimationOptionBeginFromCurrentState |
                                UIViewAnimationOptionCurveEaseInOut |
                                UIViewAnimationOptionAllowUserInteraction
                     animations:^{ host.alpha = opacity; } completion:nil];
}

static void UpdateButton(UIView *controls) {
    UIView *player = FindPlayer(controls);
    UIView *host = objc_getAssociatedObject(controls, &HostKey);
    BOOL fits = controls.window && player && CGRectGetHeight(controls.bounds) >= 126;
    if (!fits) {
        host.hidden = YES;
        return;
    }

    BOOL visible = ControlsAreVisible(controls);
    CGRect safe = UIEdgeInsetsInsetRect(controls.bounds, controls.safeAreaInsets);
    const CGFloat rowHeight = 40;
    const CGFloat touchSize = 44;
    CGRect slot = CGRectMake(CGRectGetMinX(safe) + 8, CGRectGetMinY(safe) + 50,
                             rowHeight, rowHeight);
    // Match the second row's center while keeping a 44 pt touch target.
    CGFloat expansion = (touchSize - rowHeight) / 2;
    CGRect frame = CGRectInset(slot, -expansion, -expansion);
    UIButton *button = objc_getAssociatedObject(controls, &ButtonKey);
    if (!host) {
        host = [[UIView alloc] initWithFrame:frame];
        host.hidden = YES;
        host.alpha = visible ? 1 : 0;
        host.userInteractionEnabled = visible;
        host.accessibilityElementsHidden = !visible;

        button = CreateMirrorButton(NO);
        button.frame = host.bounds;
        [host addSubview:button];
        objc_setAssociatedObject(controls, &HostKey, host, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(controls, &ButtonKey, button, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }

    // Preserve the last laid-out position while the controls fade out.
    [UIView performWithoutAnimation:^{
        if (visible || host.hidden) {
            if (!CGRectEqualToRect(host.frame, frame)) host.frame = frame;
        }
        if (host.superview != controls) [controls addSubview:host];
        host.hidden = NO;
    }];

    RefreshPlayer(player, button, nil);
    SetHostVisible(host, visible);
}

static void UpdateControlsVisibility(UIView *view, BOOL visible) {
    if ([view isKindOfClass:ControlsClass]) {
        NSNumber *previous = objc_getAssociatedObject(view, &ControlsVisibleKey);
        BOOL changed = ![previous isEqual:@(visible)];
        if (changed) {
            objc_setAssociatedObject(view, &ControlsVisibleKey, @(visible), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        UIView *host = objc_getAssociatedObject(view, &HostKey);
        if (visible && (changed || host.superview != view || host.hidden)) [view setNeedsLayout];
        SetHostVisible(host, visible);
        return;
    }
    for (UIView *child in view.subviews) UpdateControlsVisibility(child, visible);
}

static void InstallHook(Class cls, SEL selector, Method method, IMP hook) {
    if (!class_addMethod(cls, selector, hook, method_getTypeEncoding(method))) {
        class_replaceMethod(cls, selector, hook, method_getTypeEncoding(method));
    }
}

static void InstallViewCallback(Class cls, SEL selector, void (^callback)(UIView *)) {
    Method method = class_getInstanceMethod(cls, selector);
    if (!method) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIView *view) {
        ((void (*)(id, SEL))original)(view, selector);
        callback(view);
    });
    InstallHook(cls, selector, method, hook);
}

static void InstallVisibility(Class cls, SEL selector) {
    if (!cls) return;
    Method method = class_getInstanceMethod(cls, selector);
    if (!method || method_getNumberOfArguments(method) != 3) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIView *view, BOOL visible) {
        ((void (*)(id, SEL, BOOL))original)(view, selector, visible);
        BOOL shown = selector == @selector(setHidden:) ? !view.hidden : visible;
        if (![view isKindOfClass:ControlsClass]) {
            objc_setAssociatedObject(view, &ControlsVisibleKey, @(shown), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        UpdateControlsVisibility(view, shown);
    });
    InstallHook(cls, selector, method, hook);
}

static UIViewController *PlayerChild(UIViewController *controller) {
    if ([controller isKindOfClass:PlayerControllerClass]) return controller;
    for (UIViewController *child in controller.childViewControllers) {
        UIViewController *result = PlayerChild(child);
        if (result) return result;
    }
    return nil;
}

static BOOL VisibleShortsHost(UIView *view) {
    return view.window && !view.hidden && view.alpha > 0.05 &&
           CGRectGetWidth(view.bounds) > 200 && CGRectGetHeight(view.bounds) > 300;
}

static BOOL IsReelOverlay(UIView *view) {
    return [NSStringFromClass(view.class) containsString:@"ReelWatchPlaybackOverlayView"];
}

static UIView *ShortsAncestor(UIView *view) {
    for (; view; view = view.superview) {
        if ([view isKindOfClass:ShortsContainerClass]) return view;
    }
    return nil;
}

static void RefreshPreviewHost(UIView *host) {
    YTMirrorBinding *binding = objc_getAssociatedObject(host, &PreviewBindingKey);
    UIView *player = host.window ? FindPlayer(host) : nil;
    if (host.window && !player) {
        UIView *container = ShortsAncestor(host);
        player = FindPlayerBelow(container);
        if (player.window != host.window) player = nil;
    }

    if (binding.player != player) {
        NSHashTable<UIView *> *previous = objc_getAssociatedObject(binding.player, &PreviewHostsKey);
        [previous removeObject:host];
        UpdatePreview(host, nil);
        if (!binding) {
            binding = [YTMirrorBinding new];
            objc_setAssociatedObject(host, &PreviewBindingKey, binding, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        binding.player = player;
        if (player) {
            NSHashTable<UIView *> *hosts = objc_getAssociatedObject(player, &PreviewHostsKey);
            if (!hosts) {
                hosts = [NSHashTable weakObjectsHashTable];
                objc_setAssociatedObject(player, &PreviewHostsKey, hosts, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            }
            [hosts addObject:host];
        }
    }

    UIViewController *controller = ControllerForPlayer(player);
    UIViewController *root = controller ? PlaybackShortsRoot(player, controller) : nil;
    YTMirrorSession *session = objc_getAssociatedObject(root ?: controller, &SessionKey);
    NSString *identifier = SessionVideo(controller, root);
    UpdatePreview(host, [session.videoID isEqualToString:identifier] ? session : nil);
}

static UIView *ShortsHostBelow(UIView *view, BOOL overlay) {
    if (!view || view.hidden || view.alpha <= 0.05) return nil;
    if (VisibleShortsHost(view) && (overlay ? IsReelOverlay(view) :
                                   [view isKindOfClass:ShortsContainerClass])) {
        CGRect frame = [view convertRect:view.bounds toView:view.window];
        CGRect visible = CGRectIntersection(frame, view.window.bounds);
        if (!CGRectIsEmpty(visible) && CGRectGetHeight(visible) >= CGRectGetHeight(frame) * 0.6)
            return view;
    }
    for (UIView *child in view.subviews.reverseObjectEnumerator) {
        UIView *match = ShortsHostBelow(child, overlay);
        if (match) return match;
    }
    return nil;
}

static UIView *ShortsAction(UIView *view, UIView *root, NSString *identifier) {
    if (view.hidden || view.alpha <= 0.05) return nil;
    if ([view.accessibilityIdentifier isEqualToString:identifier]) {
        CGRect frame = [view convertRect:view.bounds toView:root];
        if (CGRectGetWidth(frame) > 20 && CGRectGetHeight(frame) > 20 &&
            CGRectGetMidX(frame) > CGRectGetWidth(root.bounds) * 0.55 &&
            CGRectGetMinY(frame) >= 0 && CGRectGetMaxY(frame) <= CGRectGetHeight(root.bounds)) return view;
    }
    for (UIView *child in view.subviews) {
        UIView *action = ShortsAction(child, root, identifier);
        if (action) return action;
    }
    return nil;
}

static UIView *ShortsButtonHost(UIView *root) {
    if (!VisibleShortsHost(root)) return nil;
    for (NSString *identifier in @[@"id.reel_like_button", @"id.reel_comment_button",
                                   @"id.reel_share_button", @"id.reel_remix_button", @"id.reel_pivot_button"]) {
        UIView *action = ShortsAction(root, root, identifier);
        if (!action) continue;
        for (UIView *host = action.superview; host; host = host.superview) {
            if (IsReelOverlay(host) && VisibleShortsHost(host)) return host;
            if (host == root) break;
        }
        UIView *container = ShortsAncestor(action);
        if (VisibleShortsHost(container)) return container;
    }
    return ShortsHostBelow(root, YES) ?: ShortsAncestor(root) ?: ShortsHostBelow(root, NO);
}

static CGFloat ShortsButtonTopInset(UIView *host) {
    CGFloat inset = host.safeAreaInsets.top;
    UIView *cell = nil;
    for (UIView *ancestor = host; ancestor; ancestor = ancestor.superview) {
        if ([ancestor isKindOfClass:ShortsPageCellClass]) cell = ancestor;
        if (cell && [ancestor isKindOfClass:ShortsPageRootClass]) {
            // A page entering from below can report zero top inset until it reaches the viewport.
            // Use the stationary root's inset in the page's local coordinates while it scrolls.
            CGFloat topInCell = CGRectGetMinY([host convertRect:host.bounds toView:cell]) -
                                CGRectGetMinY(cell.bounds);
            return MAX(inset, ancestor.safeAreaInsets.top - topInCell);
        }
    }
    return inset;
}

static void UpdateShortsButton(UIView *rootView, UIViewController *item) {
    UIView *host = ShortsButtonHost(rootView);
    if (!VisibleShortsHost(host)) return;

    UIView *container = ShortsAncestor(host) ?: host;
    UIButton *button = objc_getAssociatedObject(container, &ButtonKey);
    if (!button) {
        button = CreateMirrorButton(YES);
        button.enabled = NO;
        SetButtonState(button, NO, NO);
        objc_setAssociatedObject(container, &ButtonKey, button, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(button, &BindingKey, [YTMirrorBinding new], OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }

    CGRect frame = CGRectMake(round(host.safeAreaInsets.left + 8),
                              round(ShortsButtonTopInset(host) + 61), 44, 44);
    BOOL needsMount = button.superview != host;
    if (needsMount || !CGRectEqualToRect(button.frame, frame)) {
        [UIView performWithoutAnimation:^{
            if (needsMount) {
                [button removeFromSuperview];
                button.translatesAutoresizingMaskIntoConstraints = YES;
                button.autoresizingMask = UIViewAutoresizingFlexibleRightMargin |
                                          UIViewAutoresizingFlexibleBottomMargin;
            }
            button.frame = frame;
            if (needsMount) [host addSubview:button];
        }];
    }
    if (host.subviews.lastObject != button) [host bringSubviewToFront:button];

    YTMirrorBinding *binding = objc_getAssociatedObject(button, &BindingKey);
    UIView *player = FindPlayerBelow(container);
    UIViewController *controller = ControllerForPlayer(player) ?: PlayerChild(item);
    UIViewController *root = ShortsRoot(item) ?: ShortsRoot(controller) ?: ShortsRootForView(container);
    if (!player || !controller || !root) {
        binding.player = nil;
        [MirrorBadgeSessions() removeObjectForKey:button];
        button.hidden = NO;
        button.enabled = NO;
        SetButtonState(button, NO, NO);
        return;
    }
    binding.player = player;
    BindPlayback(player, controller, root);
    RefreshPlayer(player, button, nil);
}

static BOOL IsObjectArgument(Method method, unsigned index) {
    char type[16];
    method_getArgumentType(method, index, type, sizeof(type));
    return type[0] == '@';
}

static void InstallActivation(void) {
    SEL selector = NSSelectorFromString(@"playbackController:didActivateVideo:withPlaybackData:");
    Method method = class_getInstanceMethod(PlayerControllerClass, selector);
    if (!method || method_getNumberOfArguments(method) != 5 ||
        !IsObjectArgument(method, 2) || !IsObjectArgument(method, 3) || !IsObjectArgument(method, 4)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, id playback, id video, id data) {
        ((void (*)(id, SEL, id, id, id))original)(controller, selector, playback, video, data);
        if (!NSThread.isMainThread) return;
        NSString *identifier = VideoID(Get(video, @"videoID")) ?: CurrentVideo(controller);
        MirrorCaptureResponse(controller, Get(data, @"playerResponse") ?: data, identifier);
        MirrorCaptureResponse(controller, video, identifier);
        if (identifier && (Yes(video, @"isLive") || Yes(video, @"isPeggedToLive") ||
                           LivePayload(data, identifier))) {
            objc_setAssociatedObject(controller, &LiveVideoKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
        }
        RefreshBoundPlayer(ControllerPlayer(controller));
    });
    InstallHook(PlayerControllerClass, selector, method, hook);
}

static void InstallPlayerResponse(Class cls) {
    SEL selector = NSSelectorFromString(@"setPlayerResponse:CPN:");
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 4 ||
        !IsObjectArgument(method, 2) || !IsObjectArgument(method, 3)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *overlay, id response, id cpn) {
        ((void (*)(id, SEL, id, id))original)(overlay, selector, response, cpn);
        if (!NSThread.isMainThread) return;
        UIView *player = FindPlayer(overlay.viewIfLoaded);
        UIViewController *controller = ControllerForPlayer(player);
        id details = Get(Get(response, @"playerResponse") ?: response, @"videoDetails");
        NSString *identifier = VideoID(Get(details, @"videoId")) ?: VideoID(Get(details, @"videoID"));
        MirrorCaptureResponse(controller, Get(response, @"playerResponse") ?: response, identifier);
        if (identifier && LivePayload(response, identifier)) {
            objc_setAssociatedObject(controller, &LiveVideoKey, identifier, OBJC_ASSOCIATION_COPY_NONATOMIC);
        }
        RefreshBoundPlayer(player);
    });
    InstallHook(cls, selector, method, hook);
}

static void InstallFloatingUnload(void) {
    if (!FloatingPlayerClass) return;
    SEL selector = @selector(didMoveToParentViewController:);
    Method method = class_getInstanceMethod(PlayerControllerClass, selector);
    if (!method || method_getNumberOfArguments(method) != 3 || !IsObjectArgument(method, 2)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, UIViewController *parent) {
        ((void (*)(id, SEL, id))original)(controller, selector, parent);
        if (parent) {
            BOOL floating = [parent isKindOfClass:FloatingPlayerClass];
            objc_setAssociatedObject(controller, &FloatingParentKey, floating ? @YES : nil,
                                     OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            return;
        }
        if (!objc_getAssociatedObject(controller, &FloatingParentKey) ||
            controller.parentViewController || controller.viewIfLoaded.window ||
            CurrentVideo(controller)) return;

        // The close path detaches the floating player and unloads its video before reuse.
        objc_setAssociatedObject(controller, &FloatingParentKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(controller, &SessionKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        objc_setAssociatedObject(controller, &LiveVideoKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        UIView *player = ControllerPlayer(controller);
        if (!player.window) {
            UpdateRenderers(objc_getAssociatedObject(player, &StateKey), @[]);
            UpdatePlayerPreviews(player, nil);
        }
    });
    InstallHook(PlayerControllerClass, selector, method, hook);
}

static void InstallSessionRemoval(Class cls) {
    SEL selector = @selector(didMoveToParentViewController:);
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 3 || !IsObjectArgument(method, 2)) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, UIViewController *parent) {
        ((void (*)(id, SEL, id))original)(controller, selector, parent);
        if (parent || !objc_getAssociatedObject(controller, &SessionKey)) return;
        // Normal playback can reparent through nil while entering the floating player.
        __weak UIViewController *weakController = controller;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.75 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            UIViewController *removed = weakController;
            if (!removed || removed.parentViewController || removed.presentingViewController ||
                removed.viewIfLoaded.window) return;
            objc_setAssociatedObject(removed, &SessionKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            objc_setAssociatedObject(removed, &LiveVideoKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            UIView *player = ControllerPlayer(removed);
            if (![player window]) UpdateRenderers(objc_getAssociatedObject(player, &StateKey), @[]);
        });
    });
    InstallHook(cls, selector, method, hook);
}


static void InstallAppearance(Class cls, void (^refresh)(UIViewController *)) {
    SEL selector = @selector(viewDidAppear:);
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 3) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, BOOL animated) {
        ((void (*)(id, SEL, BOOL))original)(controller, selector, animated);
        refresh(controller);
        // The player can be attached after the first appearance callback.
        __weak UIViewController *weakController = controller;
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.18 * NSEC_PER_SEC)),
                       dispatch_get_main_queue(), ^{
            UIViewController *visible = weakController;
            if (visible.viewIfLoaded.window) refresh(visible);
        });
    });
    InstallHook(cls, selector, method, hook);
}

static void InstallShortsExit(Class cls) {
    SEL selector = @selector(viewDidDisappear:);
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 3) return;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIViewController *controller, BOOL animated) {
        BOOL exits = controller.isMovingFromParentViewController || controller.isBeingDismissed;
        ((void (*)(id, SEL, BOOL))original)(controller, selector, animated);
        if (exits) objc_setAssociatedObject(controller, &SessionKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    });
    InstallHook(cls, selector, method, hook);
}

#include "MemorySettings.inc"

static void MirrorTryInstallSettings(NSUInteger remaining) {
    if (InstallMirrorSettings() || !remaining) return;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(5 * NSEC_PER_SEC)),
                   dispatch_get_main_queue(), ^{ MirrorTryInstallSettings(remaining-1); });
}

__attribute__((constructor))
static void YTMirrorStart(void) {
    if (![NSBundle.mainBundle.executableURL.lastPathComponent isEqualToString:@"YouTube"]) return;

    dispatch_async(dispatch_get_main_queue(), ^{
        // YouTube can load settings classes later than its player classes.
        // Queue the next attempt only if a required hook is still missing.
        MirrorTryInstallSettings(12);
        PlayerClass = NSClassFromString(@"YTPlayerView");
        ControlsClass = NSClassFromString(@"YTMainAppControlsOverlayView");
        FloatingPlayerClass = NSClassFromString(@"YTWatchFloatingMiniplayerViewController");
        PlayerControllerClass = NSClassFromString(@"YTPlayerViewController");
        ShortsContainerClass = NSClassFromString(@"YTReelContainerView");
        ShortsPageCellClass = NSClassFromString(@"YTScrollablePageCell");
        ShortsPageRootClass = NSClassFromString(@"YTReelWatchRootView");
        if (!PlayerClass || !ControlsClass || !PlayerControllerClass) return;
        InstallViewCallback(ControlsClass, @selector(layoutSubviews), ^(UIView *controls) { UpdateButton(controls); });
        InstallViewCallback(ControlsClass, @selector(didMoveToWindow), ^(UIView *controls) { UpdateButton(controls); });
        InstallViewCallback(PlayerClass, @selector(layoutSubviews), ^(UIView *player) {
            RefreshBoundPlayer(player);
        });
        InstallActivation();
        InstallFloatingUnload();
        InstallPlayerResponse(NSClassFromString(@"YTMainAppVideoPlayerOverlayViewController"));
        // A floating player can temporarily detach while Shorts covers it.
        // Keep its controller-owned session and restore it on appearance.
        InstallAppearance(PlayerControllerClass, ^(UIViewController *controller) {
            UIView *player = ControllerPlayer(controller);
            BindPlayback(player, controller, ShortsRoot(controller));
            RefreshPlayer(player, nil, nil);
        });
        InstallAppearance(FloatingPlayerClass, ^(UIViewController *mini) {
            UIViewController *controller = PlayerChild(mini);
            UIView *player = ControllerPlayer(controller) ?: FindPlayerBelow(mini.viewIfLoaded);
            BindPlayback(player, controller, nil);
            RefreshPlayer(player, nil, nil);
        });
        InstallViewCallback(PlayerClass, @selector(didMoveToWindow), ^(UIView *player) {
            if (player.window) RefreshBoundPlayer(player);
        });
        InstallAppearance(NSClassFromString(@"YTReelContainerViewController"), ^(UIViewController *item) {
            UpdateShortsButton(item.viewIfLoaded, item);
        });
        for (NSString *name in @[@"YTReelContainerViewController", @"YTReelPlaybackViewController",
                                  @"YTReelPlayerViewController", @"YTShortsPlayerViewController",
                                  @"YTReelWatchRootViewController", @"YTAppReelWatchRootViewController"]) {
            Class cls = NSClassFromString(name);
            if (!cls) continue;
            InstallViewCallback(cls, @selector(viewDidLayoutSubviews), ^(UIView *receiver) {
                UIViewController *controller = (UIViewController *)receiver;
                UpdateShortsButton(controller.viewIfLoaded, controller);
            });
        }
        Class reelOverlay = NSClassFromString(@"YTReelWatchPlaybackOverlayView");
        if (reelOverlay) {
            InstallViewCallback(reelOverlay, @selector(layoutSubviews), ^(UIView *view) {
                UpdateShortsButton(view, nil);
            });
        }
        Class shortsRoot = NSClassFromString(@"YTReelWatchRootViewController") ?:
                           NSClassFromString(@"YTAppReelWatchRootViewController");
        InstallSessionRemoval(shortsRoot);
        InstallShortsExit(shortsRoot);
        if (ShortsContainerClass) {
            InstallViewCallback(ShortsContainerClass, @selector(layoutSubviews), ^(UIView *container) {
                UpdateShortsButton(container, nil);
            });
            InstallViewCallback(ShortsContainerClass, @selector(didMoveToWindow), ^(UIView *container) {
                UpdateShortsButton(container, nil);
            });
        }
        for (NSString *name in @[@"YTBigBoardOverlayView", @"YTStoryboardFrameView"]) {
            Class cls = NSClassFromString(name);
            if (!cls) continue;
            void (^refresh)(UIView *) = ^(UIView *host) { RefreshPreviewHost(host); };
            InstallViewCallback(cls, @selector(layoutSubviews), refresh);
            InstallViewCallback(cls, @selector(didMoveToWindow), refresh);
            InstallViewCallback(cls, @selector(didMoveToSuperview), refresh);
        }
        InstallVisibility(ControlsClass, @selector(setHidden:));
        Class overlay = NSClassFromString(@"YTMainAppVideoPlayerOverlayView");
        for (Class cls in @[ControlsClass, overlay ?: ControlsClass]) {
            InstallVisibility(cls, NSSelectorFromString(@"setOverlayVisible:"));
            InstallVisibility(cls, NSSelectorFromString(@"setControlsOverlayVisible:"));
            if (!overlay) break;
        }
    });
}
