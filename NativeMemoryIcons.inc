// Build endpoint-free host icons via the descriptor, never numeric guesses.
static id MirrorMemoryIconRenderer(NSArray<NSString *> *names) {
    id icon=MirrorNativeMessage(@"YTIIcon"), button=MirrorNativeMessage(@"YTIButtonRenderer");
    id descriptor=Get([icon class],@"descriptor");
    SEL find=NSSelectorFromString(@"fieldWithName:");
    if (!icon || !button || !MirrorMethodSignature(descriptor,find,3,'@')) return nil;
    id field=((id (*)(id,SEL,id))objc_msgSend)(descriptor,find,@"iconType");
    id enums=Get(field,@"enumDescriptor");
    SEL lookup=NSSelectorFromString(@"getValue:forEnumTextFormatName:");
    NSMethodSignature *sig=[enums methodSignatureForSelector:lookup];
    if (!MirrorMethodSignature(enums,lookup,4,'B') ||
        strcmp([sig getArgumentTypeAtIndex:2],@encode(int32_t *))!=0 ||
        [sig getArgumentTypeAtIndex:3][0]!='@') return nil;
    for (NSString *name in names) {
        int32_t value=0;
        if (!((BOOL (*)(id,SEL,int32_t *,id))objc_msgSend)(enums,lookup,&value,name)) continue;
        @try {
            [icon setValue:@(value) forKey:@"iconType"];
            if (MirrorSetMessageObject(button,@"icon",icon)) return button;
        } @catch (__unused NSException *error) {}
    }
    return nil;
}
static UIView *MirrorMemoryIconView(NSArray<NSString *> *names,NSString *fallback,UIColor *color) {
    id renderer=MirrorMemoryIconRenderer(names);
    Class cls=NSClassFromString(@"YTQTMButton");
    SEL factory=NSSelectorFromString(@"iconButton");
    if (renderer && MirrorMethodSignature(cls,factory,2,'@')) {
        @try {
            id button=((id (*)(id,SEL))objc_msgSend)(cls,factory);
            SEL set=NSSelectorFromString(@"setButtonRenderer:");
            NSMethodSignature *sig=[button methodSignatureForSelector:set];
            if ([button isKindOfClass:UIView.class] && MirrorMethodSignature(button,set,3,'v') &&
                [sig getArgumentTypeAtIndex:2][0]=='@') {
                ((void (*)(id,SEL,id))objc_msgSend)(button,set,renderer);
                ((UIView *)button).userInteractionEnabled=NO;
                return button;
            }
        } @catch (__unused NSException *error) {}
    }
    UIImageView *image=[[UIImageView alloc] initWithImage:[UIImage systemImageNamed:fallback]];
    image.contentMode=UIViewContentModeScaleAspectFit; image.tintColor=color ?: UIColor.labelColor;
    return image;
}
static BOOL MirrorMemoryConfigureSearchIcon(id entry) {
    id renderer=MirrorMemoryIconRenderer(@[@"SEARCH",@"SEARCH_CAIRO"]);
    if (!renderer) return NO;
    Class cls=MirrorMessageFieldClass(entry,@"searchButton");
    if (cls && [renderer isKindOfClass:cls] && MirrorSetMessageObject(entry,@"searchButton",renderer)) return YES;
    if (!cls) return NO;
    id wrapper=MirrorNativeMessage(NSStringFromClass(cls));
    if (wrapper && MirrorSetMessageObject(wrapper,@"buttonRenderer",renderer))
        return MirrorSetMessageObject(entry,@"searchButton",wrapper);
    return NO;
}
// Let the host manage the native icon colors; no active theme updates.
static void MirrorMemoryInstallSearchLeftView(UITextField *field) {
    if (!field || field.leftView) return;
    UIView *left=[[UIView alloc] initWithFrame:CGRectMake(0,0,56,40)];
    UIView *icon=MirrorMemoryIconView(@[@"SEARCH",@"SEARCH_CAIRO"],@"magnifyingglass",field.textColor);
    icon.frame=CGRectMake(16,8,24,24);
    [left addSubview:icon]; left.userInteractionEnabled=NO;
    field.leftView=left; field.leftViewMode=UITextFieldViewModeAlways;
}
