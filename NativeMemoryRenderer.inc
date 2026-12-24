// Construct plugin-owned native renderers without host commands or endpoints.
static BOOL MirrorSetMessageObject(id target, NSString *key, id value) {
    if (!target || !value || !key.length) return NO;
    @try {
        [target setValue:value forKey:key];
        id actual = Get(target, key);
        return actual == value || [actual isEqual:value];
    } @catch (__unused NSException *error) { return NO; }
}

// Ask the protobuf descriptor for the actual nested message class rather than
// assuming that a title or byline is a plain NSString.
static Class MirrorMessageFieldClass(id message, NSString *fieldName) {
    id descriptor = Get([message class], @"descriptor");
    SEL lookup = NSSelectorFromString(@"fieldWithName:");
    if (!MirrorMethodSignature(descriptor, lookup, 3, '@')) return Nil;
    @try {
        id field = ((id (*)(id, SEL, id))objc_msgSend)(descriptor, lookup, fieldName);
        SEL selector = NSSelectorFromString(@"messageClass");
        NSMethodSignature *signature = [field methodSignatureForSelector:selector];
        if (signature.numberOfArguments != 2) return Nil;
        char type = signature.methodReturnType[0];
        if (type != '#' && type != '@') return Nil;
        Class cls = ((Class (*)(id, SEL))objc_msgSend)(field, selector);
        Class gpb = NSClassFromString(@"GPBMessage");
        return cls && object_isClass(cls) && gpb && [cls isSubclassOfClass:gpb] ? cls : Nil;
    } @catch (__unused NSException *error) { return Nil; }
}

static BOOL MirrorSetRendererText(id renderer, NSString *field, NSString *value) {
    if (![value isKindOfClass:NSString.class] || !value.length) return NO;
    id initial = Get(renderer, field);
    if ([initial isKindOfClass:NSString.class])
        return MirrorSetMessageObject(renderer, field, value);
    Class cls = initial ? [initial class] : MirrorMessageFieldClass(renderer, field);
    Class gpb = NSClassFromString(@"GPBMessage");
    if (!cls || !gpb || ![cls isSubclassOfClass:gpb]) return NO;
    id text = MirrorNativeMessage(NSStringFromClass(cls));
    if (!text) return NO;

    // Prefer a single native text run / simpleText; never assign NSString
    // directly to a message-valued field.
    BOOL filled = MirrorSetMessageObject(text, @"simpleText", value);
    if (!filled) {
        id runs = Get(text, @"runsArray");
        if (!runs) runs = Get(text, @"runs");
        Class runClass = MirrorMessageFieldClass(text, @"runs");
        if (!runClass) runClass = MirrorMessageFieldClass(text, @"runsArray");
        // Some generated messages expose the nested type by this qualified name.
        // Only accept it if its GPB type and text API are actually present.
        if (!runClass && [NSStringFromClass(cls) isEqualToString:@"YTIFormattedString"]) {
            Class candidate = NSClassFromString(@"YTIFormattedString_Run");
            if (candidate && [candidate isSubclassOfClass:gpb] &&
                class_getInstanceMethod(candidate, NSSelectorFromString(@"text"))) runClass = candidate;
        }
        if (runClass && [runs respondsToSelector:@selector(addObject:)]) {
            id run = MirrorNativeMessage(NSStringFromClass(runClass));
            if (MirrorSetMessageObject(run, @"text", value)) {
                @try { [runs addObject:run]; filled = YES; }
                @catch (__unused NSException *error) {}
            }
        }
    }
    BOOL bound = filled && MirrorSetMessageObject(renderer, field, text);
    return bound;
}

// The host renderer exposes a scalar titleMaxLineCount field.
static NSInteger MirrorTitleLineLimit(id renderer) {
    SEL selector=NSSelectorFromString(@"titleMaxLineCount");
    if (!MirrorMethodSignature(renderer,selector,2,'i')) return -1;
    @try { return ((int32_t (*)(id,SEL))objc_msgSend)(renderer,selector); }
    @catch (__unused NSException *error) { return -1; }
}
// Prefer the native setter; otherwise answer property reads only for marked local models.
static char MirrorTitleLineLimitKey;
static BOOL MirrorTitleHooksInstalled;
static BOOL MirrorInstallTitleHooks(void) {
    if (MirrorTitleHooksInstalled) return YES;
    Class cls=NSClassFromString(@"YTICompactVideoRenderer");
    SEL countSel=NSSelectorFromString(@"titleMaxLineCount");
    SEL hasSel=NSSelectorFromString(@"hasTitleMaxLineCount");
    Method countMethod=cls ? class_getInstanceMethod(cls,countSel) : NULL;
    Method hasMethod=cls ? class_getInstanceMethod(cls,hasSel) : NULL;
    if (!MirrorHookSignature(countMethod,2,'i') ||
        !MirrorHookSignature(hasMethod,2,'B')) return NO;
    IMP originalCount=method_getImplementation(countMethod);
    IMP originalHas=method_getImplementation(hasMethod);
    IMP countHook=imp_implementationWithBlock(^int32_t(id object) {
        NSNumber *limit=objc_getAssociatedObject(object,&MirrorTitleLineLimitKey);
        if (limit) return limit.intValue;
        return ((int32_t (*)(id,SEL))originalCount)(object,countSel);
    });
    IMP hasHook=imp_implementationWithBlock(^BOOL(id object) {
        if (objc_getAssociatedObject(object,&MirrorTitleLineLimitKey)) return YES;
        return ((BOOL (*)(id,SEL))originalHas)(object,hasSel);
    });
    InstallHook(cls,countSel,countMethod,countHook);
    InstallHook(cls,hasSel,hasMethod,hasHook);
    MirrorTitleHooksInstalled=YES;
    return YES;
}

static BOOL MirrorSetTitleLineLimit(id renderer) {
    if (!MirrorMethodSignature(renderer,NSSelectorFromString(@"titleMaxLineCount"),2,'i')) return NO;
    SEL selector=NSSelectorFromString(@"setTitleMaxLineCount:");
    NSMethodSignature *signature=[renderer methodSignatureForSelector:selector];
    @try {
        if (signature.numberOfArguments==3 && signature.methodReturnType[0]=='v' &&
            strcmp([signature getArgumentTypeAtIndex:2],@encode(int32_t))==0)
            ((void (*)(id,SEL,int32_t))objc_msgSend)(renderer,selector,4);
        else [renderer setValue:@4 forKey:@"titleMaxLineCount"];
    } @catch (__unused NSException *error) {}
    if (MirrorTitleLineLimit(renderer)==4 && Yes(renderer,@"hasTitleMaxLineCount")) {
        return YES;
    }
    if (!MirrorInstallTitleHooks()) {
        return NO;
    }
    objc_setAssociatedObject(renderer,&MirrorTitleLineLimitKey,@4,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    BOOL valid=MirrorTitleLineLimit(renderer)==4 && Yes(renderer,@"hasTitleMaxLineCount");
    if (!valid) objc_setAssociatedObject(renderer,&MirrorTitleLineLimitKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return valid;
}

static id MirrorCreateVideoRenderer(NSDictionary *record, NSString *videoID) {
    id renderer = MirrorNativeMessage(@"YTICompactVideoRenderer");
    if (!renderer) return nil;
    BOOL title = MirrorSetRendererText(renderer, @"title", record[@"title"]);
    MirrorSetTitleLineLimit(renderer);
    MirrorSetRendererText(renderer, @"shortBylineText", record[@"author"]);
    BOOL identifier = MirrorSetMessageObject(renderer, @"videoId", videoID);
    id thumbnail = MirrorNativeThumbnail(record);
    if (thumbnail) MirrorSetMessageObject(renderer, @"thumbnail", thumbnail);
    // Do not send an incomplete required title or unexpected commands to the host.
    return title && identifier && !Yes(renderer, @"hasMenu") && !Yes(renderer, @"hasNavigationEndpoint") ? renderer : nil;
}

// Derive the icon enum from the installed host descriptor, never guess its number.
static BOOL MirrorSetDeleteIcon(id button) {
    id icon = MirrorNativeMessage(@"YTIIcon");
    id descriptor = Get([icon class], @"descriptor");
    SEL find = NSSelectorFromString(@"fieldWithName:");
    if (!icon || !MirrorMethodSignature(descriptor, find, 3, '@')) return NO;
    id field = ((id (*)(id, SEL, id))objc_msgSend)(descriptor, find, @"iconType");
    id enums = Get(field, @"enumDescriptor");
    SEL lookup = NSSelectorFromString(@"getValue:forEnumTextFormatName:");
    if (!MirrorMethodSignature(enums, lookup, 4, 'B')) return NO;
    NSMethodSignature *signature = [enums methodSignatureForSelector:lookup];
    const char *pointerType = [signature getArgumentTypeAtIndex:2];
    if (strcmp(pointerType, @encode(int32_t *)) != 0 ||
        [signature getArgumentTypeAtIndex:3][0] != '@') return NO;
    for (NSString *name in @[@"DELETE", @"DELETE_CAIRO", @"TRASH", @"REMOVE", @"DELETE_FOREVER"]) {
        int32_t value = 0;
        if (!((BOOL (*)(id, SEL, int32_t *, id))objc_msgSend)(enums, lookup, &value, name)) continue;
        [icon setValue:@(value) forKey:@"iconType"];
        BOOL bound = MirrorSetMessageObject(button, @"icon", icon);
        if (bound) return YES;
    }
    return NO;
}

static BOOL MirrorAppendClearAction(id renderer, NSString *labelText) {
    @try {
        id button = MirrorNativeMessage(@"YTIButtonRenderer");
        id wrapper = MirrorNativeMessage(@"YTIRenderer");
        if (!button || !wrapper) return NO;
        BOOL icon = NO;
        @try { icon = MirrorSetDeleteIcon(button); }
        @catch (__unused NSException *error) {}
        BOOL label = (labelText.length || !icon) ? MirrorSetRendererText(button, @"text", labelText.length?labelText:@"清除") : NO;
        if (!icon && !label) return NO;
        if (Yes(button, @"hasNavigationEndpoint") || Yes(button, @"hasServiceEndpoint") ||
            Yes(button, @"hasCommand") || Yes(button, @"hasOnTap")) {
        }
        // This is a protobuf extension on YTIRenderer, not a normal descriptor field.
        SEL setter = NSSelectorFromString(@"setButtonRenderer:");
        NSMethodSignature *signature = [wrapper methodSignatureForSelector:setter];
        BOOL assigned = NO;
        if (MirrorMethodSignature(wrapper, setter, 3, 'v') &&
            [signature getArgumentTypeAtIndex:2][0] == '@') {
            ((void (*)(id, SEL, id))objc_msgSend)(wrapper, setter, button);
            assigned = YES;
        } else assigned = MirrorSetMessageObject(wrapper, @"buttonRenderer", button);
        BOOL present = Yes(wrapper, @"hasButtonRenderer");
        id nested = Get(wrapper, @"buttonRenderer");
        if (!assigned || !present || ![nested isKindOfClass:[button class]]) return NO;
        id array = Get(renderer, @"endSwipeContentsArray");
        if (![array isKindOfClass:NSArray.class] || ![array respondsToSelector:@selector(addObject:)] || [array count] != 0) {
            return NO;
        }
        [array addObject:wrapper];
        id installed = Get(renderer, @"endSwipeContentsArray");
        BOOL success = [installed count]==1 && [installed firstObject]==wrapper;
        return success;
    } @catch (NSException *error) {
        return NO;
    }
}

static UIView *MirrorFindVisibleThumbnailImage(UIView *grid) {
    UIView *thumb = MirrorFindNamedView(grid, @"YTVideoThumbnailView", 0);
    UIView *image = MirrorFindNamedView(thumb, @"YTImageView", 0);
    for (UIView *v = image; v && v != grid; v = v.superview)
        if (v.hidden || v.alpha < 0.01) return nil;
    return image;
}

