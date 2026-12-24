// Persistent metadata is separate from the established ID preference key.
// All access is on the main thread; old IDs are deliberately not enriched.
static NSString *const MirrorInfoKey = @"YTMirror.Preference.VideoInfo.v1";
static NSString *const MirrorInfoChanged = @"YTMirror.MemoryChanged";
static NSString *const MirrorPosterChanged = @"YTMirror.PosterChanged";
static char MirrorMetadataKey;

static NSString *MirrorText(id value) {
    if ([value isKindOfClass:NSString.class] && [value length] && [value length] <= 2048) return value;
    for (NSString *key in @[@"simpleText", @"text", @"string"]) {
        id text = [value isKindOfClass:NSDictionary.class] ? [value objectForKey:key] : Get(value, key);
        if ([text isKindOfClass:NSString.class] && [text length] && [text length] <= 2048) return text;
    }
    return nil;
}

static id MirrorValue(id object, NSString *key) {
    return [object isKindOfClass:NSDictionary.class] ? [object objectForKey:key] : Get(object, key);
}

static NSString *MirrorInfoID(id object) {
    for (NSString *key in @[@"videoId", @"videoID", @"contentVideoID", @"currentVideoID"]) {
        NSString *identifier = VideoID(MirrorValue(object, key));
        if (identifier.length == 11) return identifier;
    }
    return nil;
}

static NSURL *MirrorPosterURL(id raw) {
    NSURL *url = [raw isKindOfClass:NSString.class] ? [NSURL URLWithString:raw] : raw;
    if (![url isKindOfClass:NSURL.class] || ![url.scheme.lowercaseString isEqualToString:@"https"]) return nil;
    NSString *host = url.host.lowercaseString;
    return ([host isEqualToString:@"ytimg.com"] || [host hasSuffix:@".ytimg.com"]) ? url : nil;
}

static double MirrorThumbNumber(id object, NSString *key) {
    id value = MirrorValue(object, key);
    if ([value isKindOfClass:NSNumber.class] || [value isKindOfClass:NSString.class]) return [value doubleValue];
    SEL sel = NSSelectorFromString(key);
    @try {
        if (TypedGetter(object, sel, 'i')) return ((int (*)(id, SEL))objc_msgSend)(object, sel);
        if (TypedGetter(object, sel, 'I')) return ((unsigned (*)(id, SEL))objc_msgSend)(object, sel);
        if (TypedGetter(object, sel, 'q')) return ((long long (*)(id, SEL))objc_msgSend)(object, sel);
        if (TypedGetter(object, sel, 'Q')) return ((unsigned long long (*)(id, SEL))objc_msgSend)(object, sel);
    } @catch (__unused NSException *e) {}
    return 0;
}

static NSDictionary *MirrorFields(id response, NSString *identifier) {
    if (!response || identifier.length != 11) return nil;
    id data = MirrorValue(response, @"playerData");
    id details = MirrorValue(response, @"videoDetails") ?: MirrorValue(data, @"videoDetails");
    NSArray *layers = @[details ?: NSNull.null, data ?: NSNull.null, response];
    BOOL verified = NO;
    for (id layer in layers) {
        NSString *found = MirrorInfoID(layer);
        if (found && ![found isEqualToString:identifier]) return nil;
        verified |= found != nil;
    }
    if (!verified) return nil;
    NSMutableDictionary *fields = [NSMutableDictionary dictionary];
    for (id layer in layers) {
        for (NSString *key in @[@"title", @"videoTitle", @"headline"]) {
            if (!fields[@"title"]) fields[@"title"] = MirrorText(MirrorValue(layer, key));
        }
        for (NSString *key in @[@"author", @"channelTitle", @"ownerChannelName", @"authorName", @"channelName"]) {
            if (!fields[@"author"]) fields[@"author"] = MirrorText(MirrorValue(layer, key));
        }
        NSArray *thumbs = MirrorValue(MirrorValue(layer, @"thumbnail"), @"thumbnails");
        if (![thumbs isKindOfClass:NSArray.class] || thumbs.count > 24) continue;
        // Match FrameStep: choose the highest declared pixel area, not list order.
        for (id thumb in thumbs.reverseObjectEnumerator) {
            NSURL *url = MirrorPosterURL(MirrorValue(thumb, @"url"));
            double w = MirrorThumbNumber(thumb, @"width"), h = MirrorThumbNumber(thumb, @"height");
            double pixels = w > 0 && h > 0 && w <= 8192 && h <= 8192 ? w*h : 0;
            if (url && (!fields[@"poster"] || pixels > [fields[@"posterPixels"] doubleValue])) {
                fields[@"poster"] = url.absoluteString;
                fields[@"posterPixels"] = @(pixels);
            }
        }
    }
    return fields.count ? fields.copy : nil;
}

static void MirrorMergeFields(NSMutableDictionary *result, NSDictionary *fields) {
    for (NSString *key in @[@"title", @"author"]) {
        if (!result[key] && fields[key]) result[key] = fields[key];
    }
    if (fields[@"poster"] && (!result[@"poster"] || [fields[@"posterPixels"] doubleValue] > [result[@"posterPixels"] doubleValue])) {
        result[@"poster"] = fields[@"poster"];
        result[@"posterPixels"] = fields[@"posterPixels"] ?: @0;
    }
}

static void MirrorCaptureResponse(UIViewController *controller, id response, NSString *identifier) {
    if (!controller || !identifier || !response) return;
    // Cache only the latest matched response on its own controller, not in preferences.
    NSDictionary *fields = MirrorFields(response, identifier);
    if (!fields.count) return;
    NSDictionary *previous = objc_getAssociatedObject(controller, &MirrorMetadataKey);
    NSMutableDictionary *merged = [NSMutableDictionary dictionaryWithDictionary:fields];
    if ([previous[@"id"] isEqualToString:identifier]) MirrorMergeFields(merged, previous);
    merged[@"id"] = identifier;
    objc_setAssociatedObject(controller, &MirrorMetadataKey, merged.copy, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}

static NSDictionary *MirrorInfoAtSave(UIViewController *controller, UIView *player, NSString *identifier) {
    NSMutableArray *queue = [NSMutableArray array];
    if (controller) [queue addObject:controller];
    if (player) [queue addObject:player];
    NSHashTable *seen = [NSHashTable hashTableWithOptions:NSPointerFunctionsObjectPointerPersonality];
    NSMutableDictionary *fields = [NSMutableDictionary dictionary];
    NSDictionary *cached = objc_getAssociatedObject(controller, &MirrorMetadataKey);
    if ([cached[@"id"] isEqualToString:identifier]) MirrorMergeFields(fields, cached);
    for (NSUInteger i = 0; i < queue.count && i < 40; i++) {
        id owner = queue[i];
        if ([seen containsObject:owner]) continue;
        [seen addObject:owner];
        MirrorMergeFields(fields, MirrorFields(owner, identifier));
        for (NSString *key in @[@"contentPlayerResponse", @"playerResponse", @"activeVideo", @"videoData",
                                @"playerData", @"parentViewController", @"playbackController",
                                @"overlayViewController", @"eventsDelegate", @"parentResponder", @"_youtubeiOSPlayerViewController", @"nextResponder"]) {
            if (queue.count >= 40) break;
            id related = MirrorValue(owner, key);
            if (related && ![seen containsObject:related] && ![queue containsObject:related]) [queue addObject:related];
        }
    }
    // Only for a newly remembered standard YouTube ID, if its payload omitted the thumbnail URL.
    NSCharacterSet *valid = [NSCharacterSet characterSetWithCharactersInString:@"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-"];
    if (!fields[@"poster"] && identifier.length == 11 &&
        [identifier rangeOfCharacterFromSet:valid.invertedSet].location == NSNotFound) {
        fields[@"poster"] = [NSString stringWithFormat:@"https://i.ytimg.com/vi/%@/mqdefault.jpg", identifier];
    }
    return fields.copy;
}

static NSMutableDictionary<NSString *, NSDictionary *> *MirrorRecords(void) {
    static NSMutableDictionary *records;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        records = [NSMutableDictionary dictionary];
        NSDictionary *saved = [NSUserDefaults.standardUserDefaults dictionaryForKey:MirrorInfoKey];
        for (NSString *identifier in RememberedVideos()) {
            NSDictionary *record = saved[identifier];
            if ([record isKindOfClass:NSDictionary.class]) records[identifier] = record;
        }
    });
    return records;
}

static NSURL *MirrorPosterFile(NSDictionary *record) {
    NSString *token = record[@"token"];
    if (![token isKindOfClass:NSString.class] || ![[NSUUID alloc] initWithUUIDString:token]) return nil;
    NSURL *base = [NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory
                                                       inDomains:NSUserDomainMask].firstObject;
    NSURL *folder = [base URLByAppendingPathComponent:@"YTMirrorPosters" isDirectory:YES];
    return [folder URLByAppendingPathComponent:[token stringByAppendingString:@".jpg"]];
}

static void MirrorPersist(void) {
    NSUserDefaults *prefs = NSUserDefaults.standardUserDefaults;
    [prefs setObject:RememberedVideos().allObjects forKey:RememberedVideosKey];
    [prefs setObject:MirrorRecords().copy forKey:MirrorInfoKey];
}

static void MirrorNotify(void) {
    [NSNotificationCenter.defaultCenter postNotificationName:MirrorInfoChanged object:nil];
}

static UIImage *MirrorLocalPoster(NSDictionary *record) {
    NSURL *file = MirrorPosterFile(record);
    return file ? [UIImage imageWithContentsOfFile:file.path] : nil;
}

static NSMutableSet<NSString *> *MirrorPendingPosters(void) {
    static NSMutableSet *pending;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ pending = [NSMutableSet set]; });
    return pending;
}

static BOOL MirrorPosterNeedsFetch(NSDictionary *record, UIImage *image) {
    NSURL *source = MirrorPosterURL(record[@"poster"]);
    if (!source) return NO;
    if (!image) return YES;
    if ([record[@"posterFrameStyleChecked"] boolValue]) return NO;
    NSString *variant = source.lastPathComponent.stringByDeletingPathExtension;
    // Migrate maxres covers cached by older versions.
    return [@[@"maxresdefault", @"mqdefault", @"default"] containsObject:variant] ||
        image.size.width * image.scale < 480;
}

static void MirrorFetchPosterCandidate(NSString *identifier, NSString *token, NSArray<NSURL *> *urls,
                                       NSUInteger index, CGFloat initialPixels, BOOL hadImage, BOOL transient) {
    if (index >= urls.count) {
        [MirrorPendingPosters() removeObject:token];
        NSDictionary *current = MirrorRecords()[identifier];
        if (!transient && hadImage && [current[@"token"] isEqual:token]) {
            NSMutableDictionary *updated = [current mutableCopy];
            updated[@"posterFrameStyleChecked"] = @YES;
            MirrorRecords()[identifier] = updated.copy;
            MirrorPersist();
        }
        return;
    }
    NSURL *url = urls[index];
    NSMutableURLRequest *request = [NSMutableURLRequest requestWithURL:url];
    request.timeoutInterval = 15;
    [[[NSURLSession sharedSession] dataTaskWithRequest:request
        completionHandler:^(NSData *data, NSURLResponse *response, NSError *error) {
        NSInteger status = [response isKindOfClass:NSHTTPURLResponse.class] ? [(NSHTTPURLResponse *)response statusCode] : 0;
        UIImage *image = !error && status == 200 && MirrorPosterURL(response.URL) && data.length <= 8*1024*1024
            ? [UIImage imageWithData:data] : nil;
        CGFloat w = image.size.width * image.scale, h = image.size.height * image.scale;
        CGFloat pixels = w*h;
        BOOL fallback = index == urls.count-1;
        BOOL preferredHQ = [url.lastPathComponent.stringByDeletingPathExtension isEqualToString:@"hqdefault"] && w >= 480;
        BOOL usable = image && w <= 8192 && h <= 8192 && h >= 90 && (w >= 480 || (fallback && w >= 120));
        dispatch_async(dispatch_get_main_queue(), ^{
            NSDictionary *current = MirrorRecords()[identifier];
            if (!IsVideoRemembered(identifier) || ![current[@"token"] isEqual:token]) {
                [MirrorPendingPosters() removeObject:token];
                return;
            }
            if (usable && (pixels > initialPixels || preferredHQ)) {
                NSURL *file = MirrorPosterFile(current);
                NSURL *folder = [file URLByDeletingLastPathComponent];
                if (file) {
                    [NSFileManager.defaultManager createDirectoryAtURL:folder withIntermediateDirectories:YES attributes:nil error:nil];
                    [folder setResourceValue:@YES forKey:NSURLIsExcludedFromBackupKey error:nil];
                    // Preserve downloaded original bytes; no JPEG recompression.
                    if ([data writeToURL:file options:NSDataWritingAtomic error:nil]) {
                        NSMutableDictionary *updated = [current mutableCopy];
                        updated[@"poster"] = url.absoluteString;
                        updated[@"posterPixels"] = @(pixels);
                        updated[@"posterFrameStyleChecked"] = @YES;
                        MirrorRecords()[identifier] = updated.copy;
                        MirrorPersist();
                        [MirrorPendingPosters() removeObject:token];
                        [NSNotificationCenter.defaultCenter postNotificationName:MirrorPosterChanged object:identifier];
                        return;
                    }
                }
            }
            MirrorFetchPosterCandidate(identifier, token, urls, index+1, initialPixels, hadImage,
                transient || error != nil || status == 429 || status >= 500);
        });
    }] resume];
}

static void MirrorFetchPoster(NSString *identifier) {
    NSDictionary *record = MirrorRecords()[identifier];
    NSString *token = record[@"token"];
    NSURL *source = MirrorPosterURL(record[@"poster"]);
    UIImage *local = MirrorLocalPoster(record);
    if (!token || !source || !MirrorPosterNeedsFetch(record, local) || [MirrorPendingPosters() containsObject:token]) return;
    [MirrorPendingPosters() addObject:token];
    NSMutableOrderedSet<NSURL *> *urls = [NSMutableOrderedSet orderedSet];
    NSCharacterSet *valid = [NSCharacterSet characterSetWithCharactersInString:@"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-"];
    // FrameStep policy: retain a good host-provided URL; upgrade default/mq
    // to hqdefault, with the original as fallback. Replace older maxres
    // caches only after a valid HQ substitute has actually downloaded.
    NSString *variant = source.lastPathComponent.stringByDeletingPathExtension;
    BOOL weak = [@[@"default", @"mqdefault"] containsObject:variant] ||
        (local && ([variant isEqualToString:@"maxresdefault"] || local.size.width*local.scale < 480));
    if (weak && identifier.length == 11 && [identifier rangeOfCharacterFromSet:valid.invertedSet].location == NSNotFound) {
        [urls addObject:[NSURL URLWithString:[NSString stringWithFormat:@"https://i.ytimg.com/vi/%@/hqdefault.jpg",identifier]]];
    }
    [urls addObject:source];
    CGFloat oldPixels = local ? local.size.width*local.scale*local.size.height*local.scale : 0;
    MirrorFetchPosterCandidate(identifier, token, urls.array, 0, oldPixels, local != nil, NO);
}

static void MirrorRemember(NSString *identifier, NSDictionary *fields) {
    if (!identifier || IsVideoRemembered(identifier)) return;
    // Initialize metadata before extending the ID set to avoid picking up stale entries.
    NSMutableDictionary *records = MirrorRecords();
    NSMutableDictionary *record = [NSMutableDictionary dictionaryWithDictionary:fields ?: @{}];
    record[@"added"] = @([NSDate.date timeIntervalSince1970]);
    record[@"token"] = NSUUID.UUID.UUIDString;
    records[identifier] = record.copy;
    [RememberedVideos() addObject:identifier];
    MirrorPersist();
    MirrorNotify();
    MirrorFetchPoster(identifier);
}

static void MirrorForget(NSArray<NSString *> *identifiers) {
    NSMutableDictionary *records = MirrorRecords();
    for (NSString *identifier in identifiers) {
        NSURL *file = MirrorPosterFile(records[identifier]);
        [RememberedVideos() removeObject:identifier];
        [records removeObjectForKey:identifier];
        if (file) [NSFileManager.defaultManager removeItemAtURL:file error:nil];
    }
    MirrorPersist();
    MirrorNotify();
}

static NSArray<NSString *> *MirrorOrderedIDs(void) {
    return [RememberedVideos().allObjects sortedArrayUsingComparator:^NSComparisonResult(NSString *a, NSString *b) {
        double x = [MirrorRecords()[a][@"added"] doubleValue];
        double y = [MirrorRecords()[b][@"added"] doubleValue];
        if (x != y) return x > y ? NSOrderedAscending : NSOrderedDescending;
        return [a compare:b];
    }];
}
