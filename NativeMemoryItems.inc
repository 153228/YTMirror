// Host model and renderer. Resolve saved covers via the native image view.
#include "NativeCover.inc"
static id MirrorNativeMessage(NSString *name) {
    Class cls = NSClassFromString(name);
    SEL factory = NSSelectorFromString(@"message");
    if (!MirrorMethodSignature(cls, factory, 2, '@')) return nil;
    @try { return ((id (*)(id, SEL))objc_msgSend)(cls, factory); }
    @catch (__unused NSException *error) { return nil; }
}

static id MirrorNativeThumbnail(NSDictionary *record) {
    NSURL *poster = MirrorPosterURL(record[@"poster"]);
    if (!poster) return nil; // Old ID-only memories are not backfilled.
    id details = MirrorNativeMessage(@"YTIThumbnailDetails");
    id thumb = MirrorNativeMessage(@"YTIThumbnailDetails_Thumbnail");
    if (!details || !thumb) return nil;
    // Use saved cover dimensions when available; otherwise provide a 16:9 hint.
    UIImage *local = MirrorLocalPoster(record);
    CGSize pixels = local ? CGSizeMake(local.size.width * local.scale, local.size.height * local.scale) : CGSizeMake(320, 180);
    if (pixels.width < 1 || pixels.height < 1 || pixels.width > 8192 || pixels.height > 8192)
        pixels = CGSizeMake(320, 180);
    @try {
        // GPB message fields and repeated thumbnail array, as used by the host.
        [thumb setValue:poster.absoluteString forKey:@"URL"];
        [thumb setValue:@((NSInteger)pixels.width) forKey:@"width"];
        [thumb setValue:@((NSInteger)pixels.height) forKey:@"height"];
        id array = [details valueForKey:@"thumbnailsArray"];
        if (![array respondsToSelector:@selector(addObject:)]) return nil;
        [array addObject:thumb];
        return details;
    } @catch (__unused NSException *error) {
        return nil;
    }
}

static id MirrorNativeVideoItem(NSString *title, NSString *author, NSString *identifier, NSDictionary *record,
                                NSString *videoID, UIViewController *settings) {
    Class cls = NSClassFromString(@"YTSettingsSectionItem");
    if (!cls) return nil;
    SEL described = NSSelectorFromString(@"itemWithTitle:titleDescription:accessibilityIdentifier:detailTextBlock:selectBlock:");
    SEL basic = NSSelectorFromString(@"itemWithTitle:accessibilityIdentifier:detailTextBlock:selectBlock:");
    id item = nil;
    (void)settings;
    // In normal browsing, tapping the row must not invoke a destructive action.
    @try {
        if (MirrorMethodSignature(cls, described, 7, '@')) {
            item = ((id (*)(id, SEL, id, id, id, id, id))objc_msgSend)(
                cls, described, title, author, identifier, nil, nil);
        } else if (MirrorMethodSignature(cls, basic, 6, '@')) {
            item = ((id (*)(id, SEL, id, id, id, id))objc_msgSend)(
                cls, basic, title, identifier, nil, nil);
            SEL description = NSSelectorFromString(@"setTitleDescription:");
            if (author.length && MirrorMethodSignature(item, description, 3, 'v'))
                ((void (*)(id, SEL, id))objc_msgSend)(item, description, author);
        }
        if (!item) return nil;
        id thumbnail = MirrorNativeThumbnail(record);
        SEL setThumbnail = NSSelectorFromString(@"setSettingThumbnailImageDetails:");
        if (thumbnail && MirrorMethodSignature(item, setThumbnail, 3, 'v'))
            ((void (*)(id, SEL, id))objc_msgSend)(item, setThumbnail, thumbnail);
        return item;
    } @catch (__unused NSException *error) {
        return nil;
    }
}

#include "NativeMemoryRenderer.inc"
#include "NativeMemoryGrid.inc"

static NSArray *MirrorNativeItems(UIViewController *settings) {
    MirrorInstallNativeCover();
    [MirrorNativeCoverIDs removeAllObjects];
    MirrorGridBeginItems(settings);
    [MirrorNativeCoverAttempts removeAllObjects];
    NSArray<NSString *> *identifiers = MirrorOrderedIDs();
    NSMutableArray *items = [NSMutableArray arrayWithCapacity:MAX(1, identifiers.count)];
    NSUInteger index = 0;
    for (NSString *videoID in identifiers) {
        NSDictionary *record = MirrorRecords()[videoID];
        NSString *title = [record[@"title"] isKindOfClass:NSString.class] && [record[@"title"] length]
            ? record[@"title"] : @"视频信息未保存";
        NSString *author = [record[@"author"] isKindOfClass:NSString.class] ? record[@"author"] : nil;
        NSString *token = record[@"token"];
        NSString *suffix = [token isKindOfClass:NSString.class] && [[NSUUID alloc] initWithUUIDString:token]
            ? token : [NSString stringWithFormat:@"Legacy.%lu", (unsigned long)index];
        index++;
        NSString *accessibility = [@"YTMirror.NativeMemory." stringByAppendingString:suffix];
        MirrorGridItemIDs[accessibility] = videoID;
        if (record && MirrorPosterURL(record[@"poster"])) MirrorNativeCoverIDs[accessibility] = videoID;
        id item = MirrorNativeVideoItem(title, author, accessibility, record, videoID, settings);
        if (item) [items addObject:item];
    }
    if (!identifiers.count) {
        id empty = MirrorNativeVideoItem(@"暂无镜像记忆", nil, @"YTMirror.NativeMemory.Empty", nil, nil, settings);
        if (empty) [items addObject:empty];
    }
    return items.copy;
}
