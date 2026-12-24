// Local-only search using the host's YTSearchBoxView and its delegate.
// Operate on the exact displayed section controller, never on history or the
// outer settings manager. No search endpoint is supplied or executed.
static char MirrorSearchStateKey;
static NSString *MirrorSearchMarker(id item) {
    id marker=Get(item,@"accessibilityIdentifier");
    return [marker isKindOfClass:NSString.class]?marker:nil;
}
static id MirrorSearchSection(UIViewController *settings, id __autoreleasing *controllerOut) {
    if (controllerOut) *controllerOut=nil;
    if (!settings || settings!=MirrorGridSettings) return nil;
    id controller=Get(settings,@"collectionViewController");
    NSArray *sections=Get(controller,@"sectionControllers");
    if (![sections isKindOfClass:NSArray.class]) return nil;
    id found=nil;
    for (id section in sections) {
        NSArray *items=Get(section,@"items");
        if (![items isKindOfClass:NSArray.class]) return nil;
        if (!items.count) continue;
        for (id item in items) {
            NSString *marker=MirrorSearchMarker(item);
            if (![marker hasPrefix:@"YTMirror.NativeMemory."]) return nil;
        }
        if (found) return nil;
        found=section;
    }
    if (found && controllerOut) *controllerOut=controller;
    return found;
}
@class YTMirrorSearchState;
// Final window-relative button geometry from the accepted device test.
static const CGFloat MirrorButtonSideInset=16, MirrorButtonBottomInset=48, MirrorButtonGap=16, MirrorButtonHeight=48, MirrorButtonFontSize=17, MirrorButtonTextAllowance=32;
static CGFloat MirrorButtonClamp(CGFloat value,CGFloat low,CGFloat high) {
    return MIN(MAX(low,value),MAX(low,high));
}
static CGRect MirrorButtonWindowRect(UIView *view) {
    UIWindow *window=view.window;
    return window?[view convertRect:window.bounds fromView:window]:view.bounds;
}
static void MirrorSelectionLayout(YTMirrorSearchState *state,UIView *container,CGRect frame);
static void MirrorSelectionReconcile(YTMirrorSearchState *state);
static void MirrorSelectionDetach(YTMirrorSearchState *state);
static void MirrorSearchPlace(YTMirrorSearchState *state,UIView *container,CGRect frame);
static BOOL MirrorInstallSearchKeyboardHooks(void);
@interface YTMirrorSearchState : NSObject
@property(nonatomic,strong) UIView *operationBar;
@property(nonatomic,strong) UITapGestureRecognizer *swipeDismissTap;
@property(nonatomic) BOOL didCloseOnVerticalPan;
@property(nonatomic) BOOL floatingButtonsReady;
@property(nonatomic) BOOL hasListBottomInset;
@property(nonatomic) CGFloat baseListBottomInset;
@property(nonatomic) CGFloat appliedListBottomInset;
@property(nonatomic,strong) UIButton *selectionButton;
@property(nonatomic,strong) UIButton *selectAllButton;
@property(nonatomic,strong) UIButton *clearButton;
@property(nonatomic,strong) NSMutableSet<NSString *> *selectedIDs;
@property(nonatomic) BOOL selecting;
@property(nonatomic) BOOL forceRefresh;
@property(nonatomic,weak) UIViewController *settings;
@property(nonatomic,weak) UICollectionView *list;
@property(nonatomic,strong) UIView *box;
@property(nonatomic) BOOL placing;
@property(nonatomic,strong) id entry;
@property(nonatomic,copy) NSString *countPlaceholder;
@property(nonatomic) NSUInteger renderedMemoryCount;
@property(nonatomic,weak) UITextField *field;
@property(nonatomic,copy) NSArray *sourceItems;
@property(nonatomic,weak) id trackedSection;
@property(nonatomic,weak) id appliedSection;
@property(nonatomic,copy) NSString *query;
@property(nonatomic,copy) NSString *rawInput;
@property(nonatomic,copy) NSString *preservedInput;
@property(nonatomic) NSUInteger preserveDepth;
@property(nonatomic) NSUInteger explicitCancelDepth;
@property(nonatomic,copy) NSString *appliedQuery;
@property(nonatomic) BOOL busy;
@property(nonatomic) BOOL scheduled;
@property(nonatomic) BOOL hasFrame;
@property(nonatomic) CGRect baseFrame;
@property(nonatomic) CGRect appliedFrame;
- (void)searchBoxView:(id)view didSearchText:(NSString *)text;
- (void)searchBoxViewDidTapCancelButton:(id)view;
- (void)editingChanged:(UITextField *)field;
- (void)editingDidEndOnExit:(UITextField *)field;
- (void)editingEnded:(UITextField *)field;
- (void)applyQuery;
- (BOOL)beginKeyboardDismissal:(NSString *)reason;
- (void)endKeyboardDismissal;
- (void)clearInput;
@end
static NSString *MirrorMemorySearchPlaceholder(void) {
    NSUInteger count=RememberedVideos().count;
    return count ? [NSString stringWithFormat:@"在 %lu 条视频中搜索",(unsigned long)count] : @"搜索视频或作者";
}
static void MirrorRefreshSearchPlaceholder(YTMirrorSearchState *state) {
    if (!state.box) return;
    NSUInteger count=RememberedVideos().count;
    if (!state.countPlaceholder || state.renderedMemoryCount!=count) {
        NSString *placeholder=MirrorMemorySearchPlaceholder();
        state.renderedMemoryCount=count;
        state.countPlaceholder=placeholder;
        MirrorSetRendererText(state.entry,@"placeholderText",placeholder);
    }
    if (state.field && ![state.field.placeholder isEqualToString:state.countPlaceholder]) state.field.placeholder=state.countPlaceholder;
}
static void MirrorRefreshMemoryCount(UIViewController *settings) {
    if (!settings.viewIfLoaded.window) return;
    YTMirrorSearchState *state=objc_getAssociatedObject(settings,&MirrorSearchStateKey);
    if (state.settings==settings) MirrorRefreshSearchPlaceholder(state);
}
static BOOL MirrorSearchTextMatches(NSString *field,NSString *query) {
    return [field isKindOfClass:NSString.class] &&
        [field rangeOfString:query options:NSCaseInsensitiveSearch|NSDiacriticInsensitiveSearch].location!=NSNotFound;
}
@implementation YTMirrorSearchState
- (BOOL)searchBoxViewShouldSearchOnEditing:(id)view { return view==self.box; }
- (BOOL)searchBoxViewShouldPersistSearchOnEndEditing:(id)view { return view==self.box; }
- (BOOL)searchBoxViewShouldDisableAutoCorrection:(id)view { return view==self.box; }
- (BOOL)searchBoxViewShouldDismissKeyboardWhenTapSearchButton:(id)view { return view==self.box; }
- (void)queueQuery:(NSString *)text {
    if (![text isKindOfClass:NSString.class]) return;
    self.query=[text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (self.scheduled) return;
    self.scheduled=YES;
    __weak YTMirrorSearchState *weakSelf=self;
    dispatch_async(dispatch_get_main_queue(),^{
        YTMirrorSearchState *state=weakSelf;
        state.scheduled=NO;
        [state applyQuery];
    });
}
- (void)recordInput:(NSString *)text {
    if (![text isKindOfClass:NSString.class]) return;
    self.rawInput=text.copy;
    [self queueQuery:text];
}
- (BOOL)beginKeyboardDismissal:(NSString *)reason {
    if (self.explicitCancelDepth) return NO;
    if (self.preserveDepth++==0) {
        NSString *text=self.field.text;
        self.preservedInput=text.length?text.copy:(self.rawInput ?: self.query ?: @"");
    }
    return YES;
}
- (void)endKeyboardDismissal {
    if (!self.preserveDepth || --self.preserveDepth) return;
    NSString *saved=self.preservedInput ?: @"";
    self.preservedInput=nil;
    if (![self.field.text isEqualToString:saved]) self.field.text=saved;
    [self recordInput:saved];
}
- (void)clearInput {
    self.rawInput=@"";
    self.field.text=@"";
    [self.field resignFirstResponder];
    [self queueQuery:@""];
}
- (void)searchBoxView:(id)view didSearchText:(NSString *)text {
    if (view!=self.box || self.settings!=MirrorGridSettings || self.preserveDepth || self.explicitCancelDepth) return;
    // Native end-editing may report an empty query after the keyboard has
    // gone away. That is not an intentional edit or an explicit clear tap.
    if (!text.length && !self.field.isFirstResponder && self.rawInput.length) {
        if (![self.field.text isEqualToString:self.rawInput]) self.field.text=self.rawInput;
        return;
    }
    [self recordInput:text];
}
- (void)searchBoxViewDidTapCancelButton:(id)view {
    if (view!=self.box || self.settings!=MirrorGridSettings) return;
    if (self.preserveDepth && !self.explicitCancelDepth) {
        return;
    }
    self.explicitCancelDepth++;
    @try { [self clearInput]; }
    @finally { self.explicitCancelDepth--; }
}
- (void)editingChanged:(UITextField *)field {
    if (field==self.field && self.settings==MirrorGridSettings && !self.preserveDepth && !self.explicitCancelDepth) {
        if (!field.isFirstResponder && !field.text.length && self.rawInput.length) return;
        [self recordInput:field.text ?: @""];
    }
}
- (void)editingEnded:(UITextField *)field {
    if (field!=self.field || self.settings!=MirrorGridSettings || self.explicitCancelDepth) return;
    BOOL preserve=[self beginKeyboardDismissal:@"editingEnded"];
    if (preserve) [self endKeyboardDismissal];
}
- (void)editingDidEndOnExit:(UITextField *)field {
    if (field!=self.field || self.settings!=MirrorGridSettings || self.explicitCancelDepth) return;
    BOOL preserve=[self beginKeyboardDismissal:@"editingDidEndOnExit"];
    @try { if (field.isFirstResponder) [field resignFirstResponder]; }
    @finally { if (preserve) [self endKeyboardDismissal]; }
}
- (void)applyQuery {
    UIViewController *settings=self.settings;
    if (self.busy || MirrorGridDeleting || !settings.viewIfLoaded.window || !self.list.window) return;
    id controller=nil, section=MirrorSearchSection(settings,&controller);
    if (!section || Get(controller,@"collectionView")!=self.list) return;
    if (!self.forceRefresh && section==self.appliedSection && [self.appliedQuery isEqual:self.query]) return;
    if (section!=self.trackedSection && section!=self.appliedSection) {
        // A host refresh has installed a new source section. Only accept an
        // independent full list (the empty placeholder is extra).
        NSArray *items=Get(section,@"items");
        NSUInteger remembered=0;
        for (id item in items) {
            NSString *vid=MirrorGridItemIDs[MirrorSearchMarker(item) ?: @""];
            if (vid && IsVideoRemembered(vid)) remembered++;
        }
        if (remembered!=RememberedVideos().count) {
            return;
        }
        self.sourceItems=items.copy;
        self.trackedSection=section;
    }
    if (!self.sourceItems || (!self.forceRefresh && !self.query.length && !self.appliedSection && section==self.trackedSection)) return;
    NSMutableArray *filtered=[NSMutableArray array];
    for (id item in self.sourceItems) {
        NSString *marker=MirrorSearchMarker(item);
        NSString *videoID=MirrorGridItemIDs[marker ?: @""];
        // Removed memories must never be resurrected by clearing the filter.
        if (!videoID || !IsVideoRemembered(videoID)) continue;
        NSDictionary *record=MirrorRecords()[videoID];
        if (!self.query.length || MirrorSearchTextMatches(record[@"title"],self.query) ||
            MirrorSearchTextMatches(record[@"author"],self.query)) [filtered addObject:item];
    }
    NSUInteger matches=filtered.count;
    if (!matches) {
        id empty=MirrorNativeVideoItem(self.query.length?@"未找到匹配视频":@"暂无镜像记忆",nil,
            @"YTMirror.NativeMemory.Empty",nil,nil,settings);
        if (!empty) return;
        [filtered addObject:empty];
    }
    SEL create=NSSelectorFromString(@"initWithTitle:items:");
    Class cls=NSClassFromString(@"YTSettingsSectionController");
    id next=[cls alloc];
    NSMethodSignature *initSig=[next methodSignatureForSelector:create];
    SEL assign=NSSelectorFromString(@"setSectionControllers:reloadData:");
    NSMethodSignature *sig=[controller methodSignatureForSelector:assign];
    if (!MirrorMethodSignature(next,create,4,'@') || [initSig getArgumentTypeAtIndex:2][0]!='@' ||
        [initSig getArgumentTypeAtIndex:3][0]!='@' || !MirrorMethodSignature(controller,assign,4,'v') ||
        [sig getArgumentTypeAtIndex:2][0]!='@' || [sig getArgumentTypeAtIndex:3][0]!='B') {
        return;
    }
    self.busy=YES;
    @try {
        next=((id (*)(id,SEL,id,id))objc_msgSend)(next,create,nil,filtered.copy);
        if (!next || [Get(next,@"items") count]!=filtered.count) return;
        for (NSString *key in @[@"removesHeaderTopPadding",@"useUpdatedSettingsColors"]) {
            SEL getter=NSSelectorFromString(key);
            NSString *setterName=[NSString stringWithFormat:@"set%@%@:",[[key substringToIndex:1] uppercaseString],[key substringFromIndex:1]];
            SEL setter=NSSelectorFromString(setterName);
            NSMethodSignature *bs=[next methodSignatureForSelector:setter];
            if (MirrorMethodSignature(section,getter,2,'B') && MirrorMethodSignature(next,setter,3,'v') &&
                [bs getArgumentTypeAtIndex:2][0]=='B')
                ((void (*)(id,SEL,BOOL))objc_msgSend)(next,setter,((BOOL (*)(id,SEL))objc_msgSend)(section,getter));
        }
        SEL delegate=NSSelectorFromString(@"setSectionControllerDelegate:");
        NSMethodSignature *ds=[next methodSignatureForSelector:delegate];
        if (!MirrorMethodSignature(next,delegate,3,'v') || [ds getArgumentTypeAtIndex:2][0]!='@') return;
        ((void (*)(id,SEL,id))objc_msgSend)(next,delegate,controller);
        if (Get(next,@"sectionControllerDelegate")!=controller) return;
        // Preserve any empty native sections; replace exactly the verified one.
        NSArray *originalSections=Get(controller,@"sectionControllers");
        if (![originalSections isKindOfClass:NSArray.class]) return;
        NSMutableArray *sections=[originalSections mutableCopy];
        NSUInteger idx=[sections indexOfObjectIdenticalTo:section];
        if (idx==NSNotFound) return;
        sections[idx]=next;
        ((void (*)(id,SEL,id,BOOL))objc_msgSend)(controller,assign,sections.copy,YES);
        NSArray *active=Get(controller,@"sectionControllers");
        if ([active isKindOfClass:NSArray.class] && [active indexOfObjectIdenticalTo:next]!=NSNotFound) {
            self.appliedSection=next; self.trackedSection=next; self.appliedQuery=self.query.copy;
            self.forceRefresh=NO;
            MirrorSelectionReconcile(self);
        }
    } @catch (__unused NSException *error) {
    } @finally { self.busy=NO; }
}
@end

// Only own the added bottom scroll allowance. Retain all host insets and
// use the same allowance in both modes; never compensate contentOffset.
static void MirrorSearchRestoreListInset(YTMirrorSearchState *state) {
    if (!state.hasListBottomInset) return;
    UICollectionView *list=state.list;
    UIEdgeInsets inset=list.contentInset;
    if (list && fabs(inset.bottom-state.appliedListBottomInset)<.01) {
        inset.bottom=state.baseListBottomInset;
        if (!UIEdgeInsetsEqualToEdgeInsets(list.contentInset,inset)) list.contentInset=inset;
    }
    state.hasListBottomInset=NO;
}
static void MirrorSearchFloatingInset(YTMirrorSearchState *state,CGFloat requiredAdjustedBottom) {
    UICollectionView *list=state.list;
    UIEdgeInsets current=list.contentInset;
    CGFloat base=(state.hasListBottomInset && fabs(current.bottom-state.appliedListBottomInset)<.01)
        ?state.baseListBottomInset:current.bottom;
    CGFloat automatic=list.adjustedContentInset.bottom-current.bottom;
    CGFloat desired=MAX(base,requiredAdjustedBottom-automatic);
    if (!state.hasListBottomInset || fabs(state.appliedListBottomInset-desired)>.01)
    state.baseListBottomInset=base;
    state.appliedListBottomInset=desired;
    state.hasListBottomInset=YES;
    if (fabs(current.bottom-desired)>.01) {
        current.bottom=desired;
        list.contentInset=current;
    }
}
// Fixed native search box directly above the list. No additional header,
// pan target, scroll delegate, scroll offset correction or animation.
static void MirrorSearchPlace(YTMirrorSearchState *state,UIView *container,CGRect frame) {
    if (!state || state.placing || !state.box || !state.list || !container) return;
    state.placing=YES;
    @try {
        if (CGRectGetWidth(frame)<240 || CGRectGetHeight(frame)<120) {
            state.box.hidden=YES; state.operationBar.hidden=YES; MirrorSearchRestoreListInset(state); return;
        }
        CGFloat width=CGRectGetWidth(frame);
        CGSize preferred=[state.box sizeThatFits:CGSizeMake(width,80)];
        CGFloat height=isfinite(preferred.height) && preferred.height>=32 && preferred.height<=80?preferred.height:44;
        CGRect window=MirrorButtonWindowRect(container);
        CGFloat low=CGRectGetMinY(frame)+height+MirrorButtonHeight;
        CGFloat high=MIN(CGRectGetMaxY(frame),CGRectGetMaxY(window)-8);
        if (high<low) {
            state.box.hidden=YES; state.operationBar.hidden=YES;
            MirrorSearchRestoreListInset(state); return;
        }
        CGFloat bottom=MirrorButtonClamp(CGRectGetMaxY(window)-MirrorButtonBottomInset,low,high);
        CGFloat barTop=MAX(CGRectGetMinY(frame)+height,bottom-MirrorButtonHeight-4);
        CGFloat barBottom=MIN(CGRectGetMaxY(frame),bottom+4);
        CGRect searchFrame=CGRectMake(CGRectGetMinX(frame),CGRectGetMinY(frame),width,height);
        state.box.hidden=NO;
        if (state.box.superview!=container) [container addSubview:state.box];
        if (!CGRectEqualToRect(state.box.frame,searchFrame)) state.box.frame=searchFrame;
        MirrorSelectionLayout(state,container,CGRectMake(CGRectGetMinX(frame),barTop,width,barBottom-barTop));

        // Restore the original reserved bar if the native background setter
        // is unavailable; do not leave transparent text over moving content.
        CGFloat listBottom=state.floatingButtonsReady?CGRectGetMaxY(frame):barTop;
        CGRect adjusted=CGRectMake(CGRectGetMinX(frame),CGRectGetMaxY(searchFrame),width,
            MAX(0,listBottom-CGRectGetMaxY(searchFrame)));
        state.baseFrame=frame; state.appliedFrame=adjusted; state.hasFrame=YES;
        if (!state.floatingButtonsReady) MirrorSearchRestoreListInset(state);
        if (!CGRectEqualToRect(state.list.frame,adjusted)) state.list.frame=adjusted;
        if (state.floatingButtonsReady) MirrorSearchFloatingInset(state,MAX(0,CGRectGetMaxY(adjusted)-barTop));
        if ([container.subviews indexOfObjectIdenticalTo:state.box]<[container.subviews indexOfObjectIdenticalTo:state.list])
            [container bringSubviewToFront:state.box];
        if ([container.subviews indexOfObjectIdenticalTo:state.operationBar]<[container.subviews indexOfObjectIdenticalTo:state.list])
            [container bringSubviewToFront:state.operationBar];
    } @finally { state.placing=NO; }
}

static void MirrorSearchLayout(UIViewController *settings) {
    if (!NSThread.isMainThread || !settings.viewIfLoaded.window) return;
    YTMirrorSearchState *state=objc_getAssociatedObject(settings,&MirrorSearchStateKey);
    if (state.busy || state.placing) return;
    id controller=nil, section=MirrorSearchSection(settings,&controller);
    UICollectionView *list=Get(controller,@"collectionView");
    if (!section || ![list isKindOfClass:UICollectionView.class] || !list.superview || !list.window) {
        if (state && (settings!=MirrorGridSettings || !section)) {
            MirrorSearchRestoreListInset(state);
            if (state.hasFrame && CGRectEqualToRect(state.list.frame,state.appliedFrame)) state.list.frame=state.baseFrame;
            MirrorSelectionDetach(state);
            [state.box removeFromSuperview];
            objc_setAssociatedObject(settings,&MirrorSearchStateKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        }
        return;
    }
    UIView *container=list.superview;
    if (container!=settings.viewIfLoaded && ![container isDescendantOfView:settings.viewIfLoaded]) return;
    if (!state) {
        state=[YTMirrorSearchState new]; state.settings=settings; state.list=list; state.query=@""; state.rawInput=@"";
        state.sourceItems=[Get(section,@"items") copy]; state.trackedSection=section;
        objc_setAssociatedObject(settings,&MirrorSearchStateKey,state,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    if (state.list!=list || (state.box.superview && state.box.superview!=container)) return;
    if (!state.box) {
        @try {
            Class cls=NSClassFromString(@"YTSearchBoxView");
            if (!cls || ![cls isSubclassOfClass:UIView.class]) return;
            MirrorInstallSearchKeyboardHooks();
            UIView *box=[[cls alloc] initWithFrame:CGRectMake(0,0,MAX(180,CGRectGetWidth(list.bounds)),44)];
            id entry=MirrorNativeMessage(@"YTISearchBoxRenderer");
            SEL setEntry=NSSelectorFromString(@"setEntry:"), setDelegate=NSSelectorFromString(@"setDelegate:");
            NSMethodSignature *es=[box methodSignatureForSelector:setEntry], *ds=[box methodSignatureForSelector:setDelegate];
            if (!entry || !MirrorMethodSignature(box,setEntry,3,'v') || [es getArgumentTypeAtIndex:2][0]!='@' ||
                !MirrorMethodSignature(box,setDelegate,3,'v') || [ds getArgumentTypeAtIndex:2][0]!='@') return;
            // A fresh endpoint-free renderer; placeholder can fall back to the
            // genuine input field if the generated property is read-only.
            MirrorSetRendererText(entry,@"placeholderText",MirrorMemorySearchPlaceholder());
            if (Get(entry,@"endpoint") && Yes(entry,@"hasEndpoint")) return;
            BOOL nativeIcon=MirrorMemoryConfigureSearchIcon(entry);
            ((void (*)(id,SEL,id))objc_msgSend)(box,setEntry,entry);
            ((void (*)(id,SEL,id))objc_msgSend)(box,setDelegate,state);
            state.box=box; state.entry=entry;
            id field=Get(box,@"searchLabel");
            if (![field isKindOfClass:UITextField.class]) field=Get(box,@"searchLabelWithFontAttributes");
            if ([field isKindOfClass:UITextField.class]) {
                state.field=field; state.field.placeholder=MirrorMemorySearchPlaceholder();
                if (!nativeIcon) MirrorMemoryInstallSearchLeftView(state.field);
                [state.field addTarget:state action:@selector(editingChanged:) forControlEvents:UIControlEventEditingChanged];
                [state.field addTarget:state action:@selector(editingDidEndOnExit:) forControlEvents:UIControlEventEditingDidEndOnExit];
                [state.field addTarget:state action:@selector(editingEnded:) forControlEvents:UIControlEventEditingDidEnd];
            }
            if (Get(box,@"delegate")!=state) { state.box=nil; state.entry=nil; return; }
            box.accessibilityIdentifier=@"YTMirror.LocalSearch";
            [container addSubview:box];
        } @catch (NSException *error) {
            MirrorSelectionDetach(state);
            [state.box removeFromSuperview]; state.box=nil;
            return;
        }
    }
    if (!state.box) return;
    CGRect frame=list.frame;
    if (state.hasFrame && CGRectEqualToRect(frame,state.appliedFrame)) frame=state.baseFrame;
    MirrorSearchPlace(state,container,frame);
    if (section!=state.trackedSection && section!=state.appliedSection && !state.query.length) { state.sourceItems=[Get(section,@"items") copy]; state.trackedSection=section; MirrorSelectionReconcile(state); }
    if (section!=state.trackedSection && section!=state.appliedSection && state.query.length && !state.scheduled) {
        state.scheduled=YES;
        __weak YTMirrorSearchState *weak=state;
        dispatch_async(dispatch_get_main_queue(),^{YTMirrorSearchState *s=weak;s.scheduled=NO;[s applyQuery];});
    }
}
static YTMirrorSearchState *MirrorSearchStateForBox(id box) {
    id target=Get(box,@"delegate");
    if (![target isKindOfClass:YTMirrorSearchState.class]) return nil;
    YTMirrorSearchState *state=target;
    return state.box==box && state.settings==MirrorGridSettings &&
        objc_getAssociatedObject(state.settings,&MirrorSearchStateKey)==state ? state:nil;
}
static BOOL MirrorInstallSearchKeyboardHooks(void) {
    static BOOL returnInstalled, endInstalled, cancelInstalled;
    static NSUInteger dismissalMask;
    if (returnInstalled && endInstalled && cancelInstalled && dismissalMask==15) return YES;
    Class cls=NSClassFromString(@"YTSearchBoxView");
    if (!cls) return NO;
    SEL ret=NSSelectorFromString(@"textFieldShouldReturn:");
    Method rm=class_getInstanceMethod(cls,ret);
    if (!returnInstalled && MirrorHookSignature(rm,3,'B') && IsObjectArgument(rm,2)) {
        IMP original=method_getImplementation(rm);
        IMP hook=imp_implementationWithBlock(^BOOL(id box,UITextField *field){
            YTMirrorSearchState *s=MirrorSearchStateForBox(box);
            if (!s || field!=s.field) return ((BOOL(*)(id,SEL,id))original)(box,ret,field);
            BOOL preserve=[s beginKeyboardDismissal:@"return"];
            @try {
                BOOL result=((BOOL(*)(id,SEL,id))original)(box,ret,field);
                if (field.isFirstResponder) [field resignFirstResponder];
                return result;
            } @finally { if (preserve) [s endKeyboardDismissal]; }
        });
        InstallHook(cls,ret,rm,hook);
        returnInstalled=YES;
    }
    SEL end=NSSelectorFromString(@"textFieldDidEndEditing:");
    Method em=class_getInstanceMethod(cls,end);
    if (!endInstalled && MirrorHookSignature(em,3,'v') && IsObjectArgument(em,2)) {
        IMP original=method_getImplementation(em);
        IMP hook=imp_implementationWithBlock(^(id box,UITextField *field){
            YTMirrorSearchState *s=MirrorSearchStateForBox(box);
            if (!s || field!=s.field) { ((void(*)(id,SEL,id))original)(box,end,field); return; }
            BOOL preserve=[s beginKeyboardDismissal:@"endEditing"];
            @try { ((void(*)(id,SEL,id))original)(box,end,field); }
            @finally { if (preserve) [s endKeyboardDismissal]; }
        });
        InstallHook(cls,end,em,hook);
        endInstalled=YES;
    }
    // These are verified native dismissal paths. Preserve only our own input;
    // let the native focus/cancel-button appearance and animations run.
    NSArray<NSString *> *dismissalNames=@[@"dismissKeyboard",@"loseFocus",@"didTapDimView",@"didTapSearchButton"];
    for (NSUInteger i=0;i<dismissalNames.count;i++) {
        NSUInteger bit=1UL<<i;
        if (dismissalMask & bit) continue;
        NSString *name=dismissalNames[i];
        SEL sel=NSSelectorFromString(name);
        Method m=class_getInstanceMethod(cls,sel);
        if (!MirrorHookSignature(m,2,'v')) continue;
        IMP original=method_getImplementation(m);
        IMP hook=imp_implementationWithBlock(^(id box){
            YTMirrorSearchState *s=MirrorSearchStateForBox(box);
            if (!s) { ((void(*)(id,SEL))original)(box,sel); return; }
            BOOL preserve=[s beginKeyboardDismissal:name];
            @try {
                ((void(*)(id,SEL))original)(box,sel);
                if ([name isEqualToString:@"didTapSearchButton"] && s.field.isFirstResponder)
                    [s.field resignFirstResponder];
            } @finally { if (preserve) [s endKeyboardDismissal]; }
        });
        InstallHook(cls,sel,m,hook);
        dismissalMask |= bit;
    }
    SEL cancel=NSSelectorFromString(@"didTapCancelButton");
    Method cm=class_getInstanceMethod(cls,cancel);
    if (!cancelInstalled && MirrorHookSignature(cm,2,'v')) {
        IMP original=method_getImplementation(cm);
        IMP hook=imp_implementationWithBlock(^(id box){
            YTMirrorSearchState *s=MirrorSearchStateForBox(box);
            if (!s || s.preserveDepth) { ((void(*)(id,SEL))original)(box,cancel); return; }
            s.explicitCancelDepth++;
            @try {
                ((void(*)(id,SEL))original)(box,cancel);
                [s clearInput];
            } @finally { s.explicitCancelDepth--; }
        });
        InstallHook(cls,cancel,cm,hook);
        cancelInstalled=YES;
    }
    return returnInstalled && endInstalled && cancelInstalled && dismissalMask==15;
}
static BOOL MirrorInstallMemorySearch(void) {
    BOOL keyboardInstalled=MirrorInstallSearchKeyboardHooks();
    static BOOL installed;
    if (installed) return keyboardInstalled;
    Class cls=NSClassFromString(@"YTSettingsViewController");
    SEL sel=@selector(viewDidLayoutSubviews);
    Method m=cls?class_getInstanceMethod(cls,sel):NULL;
    if (!MirrorHookSignature(m,2,'v')) return NO;
    IMP old=method_getImplementation(m);
    IMP hook=imp_implementationWithBlock(^(UIViewController *settings){
        ((void (*)(id,SEL))old)(settings,sel);
        if (settings==MirrorGridSettings || objc_getAssociatedObject(settings,&MirrorSearchStateKey)) MirrorSearchLayout(settings);
    });
    InstallHook(cls,sel,m,hook); installed=YES;
    return keyboardInstalled;
}

static void MirrorRefreshAfterLastRemoval(UIViewController *settings) {
    YTMirrorSearchState *state=objc_getAssociatedObject(settings,&MirrorSearchStateKey);
    if (state && state.settings==settings) {
        state.forceRefresh=YES;
        [state applyQuery];
        if (!state.forceRefresh) return;
    }
    MirrorReloadNativeMemory(settings);
}
