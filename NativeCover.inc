// Feed saved images to the host's existing native thumbnail view.
// Preserve the host image component; adjust geometry only for plugin rows.
static NSMutableDictionary<NSString *, NSString *> *MirrorNativeCoverIDs;
static NSCache<NSString *, UIImage *> *MirrorNativeCoverCache;
static NSMutableSet<NSString *> *MirrorNativeCoverAttempts;
static NSHashTable<UIView *> *MirrorNativeCoverCells;
static char NativeCoverMarkerKey, NativeCoverViewKey, NativeCoverImageKey, NativeCoverBusyKey;
static char NativeCoverStyleKey;
// Implemented after the verified renderer helpers in NativeMemoryItems.inc.
static BOOL MirrorNativeGridLayout(UIView *cell);
static void MirrorNativeGridReset(UIView *cell);
static BOOL MirrorSelectionSuppressCellFeedback(UIView *cell);

#include "NativeMemoryLayout.inc"
#include "NativeMemoryRuntime.inc"

static void MirrorNativeRestoreStyle(UIView *cell) {
    NSDictionary *saved = objc_getAssociatedObject(cell, &NativeCoverStyleKey);
    if (!saved) return;
    objc_setAssociatedObject(cell, &NativeCoverStyleKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    UIView *view = saved[@"view"];
    SEL round = NSSelectorFromString(@"setRoundImage:");
    SEL width = NSSelectorFromString(@"setPreferredMaxLayoutWidth:");
    SEL radius = NSSelectorFromString(@"setCornerRadius:");
    @try {
        if (MirrorMethodSignature(view, round, 3, 'v'))
            ((void (*)(id, SEL, BOOL))objc_msgSend)(view, round, [saved[@"round"] boolValue]);
        if (saved[@"width"] && MirrorMethodSignature(view, width, 3, 'v'))
            ((void (*)(id, SEL, CGFloat))objc_msgSend)(view, width, [saved[@"width"] doubleValue]);
        if (saved[@"radius"] && MirrorMethodSignature(view, radius, 3, 'v'))
            ((void (*)(id, SEL, CGFloat))objc_msgSend)(view, radius, [saved[@"radius"] doubleValue]);
        view.contentMode = [saved[@"mode"] integerValue];
    } @catch (__unused NSException *error) {}
}

static BOOL MirrorNativeConfigureStyle(UIView *cell, id object, UIImage *image, NSDictionary *record) {
    if (![object isKindOfClass:UIView.class] || !image || image.size.height <= 0) return NO;
    UIView *view = object;
    NSDictionary *saved = objc_getAssociatedObject(cell, &NativeCoverStyleKey);
    if (saved && saved[@"view"] == view) return NO;
    if (saved) MirrorNativeRestoreStyle(cell);
    SEL setRound = NSSelectorFromString(@"setRoundImage:");
    SEL getWidth = NSSelectorFromString(@"preferredMaxLayoutWidth");
    SEL setWidth = NSSelectorFromString(@"setPreferredMaxLayoutWidth:");
    if (!MirrorMethodSignature(view, setRound, 3, 'v')) return NO;
    @try {
        // Capture the native values so reused cells in other settings are restored.
        id round = [view valueForKey:@"roundImage"];
        if (![round isKindOfClass:NSNumber.class]) return NO;
        NSMutableDictionary *style = [@{@"view":view, @"round":round, @"mode":@(view.contentMode)} mutableCopy];
        if (MirrorMethodSignature(view, getWidth, 2, 'd') && MirrorMethodSignature(view, setWidth, 3, 'v')) {
            CGFloat originalWidth = ((CGFloat (*)(id, SEL))objc_msgSend)(view, getWidth);
            style[@"width"] = @(originalWidth);
        }
        SEL getRadius = NSSelectorFromString(@"cornerRadius");
        SEL setRadius = NSSelectorFromString(@"setCornerRadius:");
        NSMethodSignature *radiusSignature = [view methodSignatureForSelector:setRadius];
        if (MirrorMethodSignature(view, getRadius, 2, 'd') && MirrorMethodSignature(view, setRadius, 3, 'v') &&
            strcmp([radiusSignature getArgumentTypeAtIndex:2], @encode(CGFloat)) == 0)
            style[@"radius"] = @(((CGFloat (*)(id, SEL))objc_msgSend)(view, getRadius));
        objc_setAssociatedObject(cell, &NativeCoverStyleKey, style.copy, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        ((void (*)(id, SEL, BOOL))objc_msgSend)(view, setRound, NO);
        if (style[@"radius"]) ((void (*)(id, SEL, CGFloat))objc_msgSend)(view, setRadius, 8.0);
        // hqdefault conventionally contains a 16:9 picture in a 4:3 frame;
        // use FrameStep's aspect-fill for that variant only, without stretching.
        NSString *variant = MirrorPosterURL(record[@"poster"]).lastPathComponent.stringByDeletingPathExtension;
        view.contentMode = [variant isEqualToString:@"hqdefault"] ? UIViewContentModeScaleAspectFill : UIViewContentModeScaleAspectFit;
        if (style[@"width"]) {
            CGFloat desired = MirrorNativeLargeWidth(CGRectGetWidth(cell.bounds));
            if (desired > 0) ((void (*)(id, SEL, CGFloat))objc_msgSend)(view, setWidth, desired);
        }
        [view invalidateIntrinsicContentSize];
        [cell setNeedsLayout];
        return YES;
    } @catch (__unused NSException *error) {
        MirrorNativeRestoreStyle(cell);
        return NO;
    }
}

static void MirrorNativeResetCover(UIView *cell) {
    objc_setAssociatedObject(cell, &NativeCoverMarkerKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(cell, &NativeCoverViewKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(cell, &NativeCoverImageKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static void MirrorNativeApplyCover(UIView *cell) {
    if (!NSThread.isMainThread || [objc_getAssociatedObject(cell, &NativeCoverBusyKey) boolValue]) return;
    NSString *marker = cell.accessibilityIdentifier;
    NSString *videoID = marker ? MirrorNativeCoverIDs[marker] : nil;
    if (!videoID || ![marker hasPrefix:@"YTMirror.NativeMemory."]) {
        // Reused host cells never receive plugin images.
        MirrorNativeRestoreStyle(cell);
        MirrorNativeResetCover(cell);
        return;
    }
    NSDictionary *record = MirrorRecords()[videoID];
    NSString *token = record[@"token"];
    if (![token isKindOfClass:NSString.class] || !token.length) return;
    id view = Get(cell, @"thumbnailImageView");
    SEL setImage = NSSelectorFromString(@"setImage:animated:");
    if (!MirrorMethodSignature(view, setImage, 4, 'v')) return;
    [MirrorNativeCoverCells addObject:cell];
    UIImage *image = [MirrorNativeCoverCache objectForKey:token];
    if (!image) {
        image = MirrorLocalPoster(record);
        if (image) [MirrorNativeCoverCache setObject:image forKey:token];
    }
    if (MirrorPosterNeedsFetch(record, image) && ![MirrorNativeCoverAttempts containsObject:token]) {
        [MirrorNativeCoverAttempts addObject:token];
        MirrorFetchPoster(videoID);
    }
    if (!image) return;
    if (MirrorNativeConfigureStyle(cell, view, image, record)) MirrorNativeResetCover(cell);
    id current = Get(view, @"image");
    if ([objc_getAssociatedObject(cell, &NativeCoverMarkerKey) isEqual:marker] &&
        objc_getAssociatedObject(cell, &NativeCoverViewKey) == view &&
        objc_getAssociatedObject(cell, &NativeCoverImageKey) == current) return;
    objc_setAssociatedObject(cell, &NativeCoverBusyKey, @YES, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    @try {
        ((void (*)(id, SEL, id, BOOL))objc_msgSend)(view, setImage, image, NO);
        objc_setAssociatedObject(cell, &NativeCoverMarkerKey, marker, OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(cell, &NativeCoverViewKey, view, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        // Compare the native component's actual output, which may be rounded.
        objc_setAssociatedObject(cell, &NativeCoverImageKey, Get(view, @"image"), OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    } @catch (__unused NSException *exception) {
        MirrorNativeResetCover(cell);
    } @finally {
        objc_setAssociatedObject(cell, &NativeCoverBusyKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
}

static BOOL MirrorInstallNativeCover(void) {
    BOOL rowSizeInstalled=MirrorNativeInstallRowSize();
    static BOOL layoutInstalled, reuseInstalled, detailsInstalled, observerInstalled, highlightInstalled;
    if (!MirrorNativeCoverCache) {
        MirrorNativeCoverCache = [NSCache new];
        MirrorNativeCoverCache.countLimit = 64;
        MirrorNativeCoverCells = [NSHashTable weakObjectsHashTable];
        MirrorNativeCoverAttempts = [NSMutableSet set];
        MirrorNativeCoverIDs = [NSMutableDictionary dictionary];
    }
    if (!observerInstalled) {
        observerInstalled = YES;
        [NSNotificationCenter.defaultCenter addObserverForName:MirrorPosterChanged object:nil queue:NSOperationQueue.mainQueue
            usingBlock:^(NSNotification *note) {
                NSString *token = MirrorRecords()[note.object][@"token"];
                if (token) [MirrorNativeCoverCache removeObjectForKey:token];
                for (UIView *cell in MirrorNativeCoverCells.allObjects) {
                    NSString *marker = cell.accessibilityIdentifier;
                    if (marker && [MirrorNativeCoverIDs[marker] isEqual:note.object]) {
                        MirrorNativeRestoreStyle(cell);
                        MirrorNativeResetCover(cell);
                        [cell setNeedsLayout];
                    }
                }
            }];
    }
    Class cls = NSClassFromString(@"YTSettingsCell");
    if (!cls) return NO;
    SEL layout = @selector(layoutSubviews);
    Method method = class_getInstanceMethod(cls, layout);
    if (!layoutInstalled && MirrorHookSignature(method, 2, 'v')) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^(UIView *cell) {
            ((void (*)(id, SEL))original)(cell, layout);
            if (!MirrorNativeGridLayout(cell)) {
                MirrorNativeApplyCover(cell);
                MirrorNativeLargeLayout(cell);
            }
        });
        InstallHook(cls, layout, method, hook);
        layoutInstalled = YES;
    }
    SEL highlighted = @selector(setHighlighted:);
    method = class_getInstanceMethod(cls, highlighted);
    if (!highlightInstalled && MirrorHookSignature(method, 3, 'v')) {
        char arg[16]; method_getArgumentType(method, 2, arg, sizeof(arg));
        if (arg[0]=='B' || arg[0]=='c') {
            IMP original = method_getImplementation(method);
            IMP hook = imp_implementationWithBlock(^(UIView *cell, BOOL value) {
                if (value && MirrorSelectionSuppressCellFeedback(cell)) value=NO;
                ((void (*)(id,SEL,BOOL))original)(cell,highlighted,value);
            });
            InstallHook(cls, highlighted, method, hook);
            highlightInstalled=YES;
        }
    }
    SEL reuse = @selector(prepareForReuse);
    method = class_getInstanceMethod(cls, reuse);
    if (!reuseInstalled && MirrorHookSignature(method, 2, 'v')) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^(UIView *cell) {
            MirrorNativeGridReset(cell);
            MirrorNativeRestoreTitle(cell);
            MirrorNativeRestoreStyle(cell);
                MirrorNativeResetCover(cell);
            ((void (*)(id, SEL))original)(cell, reuse);
        });
        InstallHook(cls, reuse, method, hook);
        reuseInstalled = YES;
    }
    SEL details = NSSelectorFromString(@"setThumbnailWithThumbnailDetails:");
    method = class_getInstanceMethod(cls, details);
    if (!detailsInstalled && MirrorHookSignature(method, 3, 'v') && IsObjectArgument(method, 2)) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^(UIView *cell, id thumbnail) {
            MirrorNativeGridReset(cell);
            MirrorNativeRestoreTitle(cell);
            MirrorNativeRestoreStyle(cell);
            MirrorNativeResetCover(cell);
            ((void (*)(id, SEL, id))original)(cell, details, thumbnail);
            if ([cell.accessibilityIdentifier hasPrefix:@"YTMirror.NativeMemory."]) [cell setNeedsLayout];
        });
        InstallHook(cls, details, method, hook);
        detailsInstalled = YES;
    }
    return rowSizeInstalled && layoutInstalled && reuseInstalled && detailsInstalled && observerInstalled && highlightInstalled;
}
