// Selection belongs solely to the plugin memory section; no host commands.
static YTMirrorSearchState *MirrorSelectionState(UIViewController *settings) {
    if (!settings || settings!=MirrorGridSettings) return nil;
    return objc_getAssociatedObject(settings,&MirrorSearchStateKey);
}
// Use the same native slide exit as the single-clear handler. Limit the
// observer to visible, still-bound plugin rows in this exact collection.
static NSArray<YTMirrorNativeRow *> *MirrorExpandedMemoryRows(YTMirrorSearchState *state) {
    if (!state || state!=MirrorSelectionState(state.settings) || !state.list.window ||
        state.busy || MirrorGridDeleting || !MirrorSearchSection(state.settings,NULL)) return @[];
    NSMutableArray<YTMirrorNativeRow *> *rows=[NSMutableArray array];
    for (UIView *cell in MirrorGridVisibleCells.allObjects) {
        YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
        if (row.settings!=state.settings || row.deleting || !MirrorGridIsCurrent(row) ||
            ![cell isDescendantOfView:state.list] || !row.grid.window) continue;
        UIView *slide=MirrorFindNamedView(row.grid,@"YTSlideForActionsView",0);
        if (Yes(slide,@"isExpanded")) [rows addObject:row];
    }
    return rows.copy;
}
static BOOL MirrorTouchInClearAction(YTMirrorNativeRow *row,UITouch *touch) {
    id candidate=Get(row.grid,@"swipeToRevealButton");
    if (![candidate isKindOfClass:UIControl.class]) return NO;
    UIView *button=candidate;
    if (touch.view==button || [touch.view isDescendantOfView:button]) return YES;
    // Also preserve touches on the visible native action area itself.
    return button.window && !button.hidden && button.alpha>.01 &&
        CGRectContainsPoint(button.bounds,[touch locationInView:button]);
}
static void MirrorCloseMemorySwipes(YTMirrorSearchState *state,NSString *reason) {
    SEL exit=NSSelectorFromString(@"exitActionConfirmationMode");
    for (YTMirrorNativeRow *row in MirrorExpandedMemoryRows(state)) {
        UIView *slide=MirrorFindNamedView(row.grid,@"YTSlideForActionsView",0);
        if (!MirrorMethodSignature(slide,exit,2,'v')) {
            continue;
        }
        @try {
            ((void (*)(id,SEL))objc_msgSend)(slide,exit);
        } @catch(NSException *error) {
        }
    }
}
static BOOL MirrorSelectionSuppressCellFeedback(UIView *cell) {
    YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
    return row.selectionOverlay!=nil && MirrorGridIsCurrent(row) && MirrorSelectionState(row.settings).selecting;
}
static BOOL MirrorSelectionEnabled(UIViewController *settings) {
    return MirrorSelectionState(settings).selecting;
}
static NSSet<NSString *> *MirrorSelectionVisibleIDs(YTMirrorSearchState *state) {
    NSMutableSet *ids=[NSMutableSet set];
    id section=MirrorSearchSection(state.settings,NULL);
    for (id item in Get(section,@"items")) {
        NSString *vid=MirrorGridItemIDs[MirrorSearchMarker(item) ?: @""];
        if (vid && IsVideoRemembered(vid)) [ids addObject:vid];
    }
    return ids.copy;
}
// Only actual button subviews receive touches; the transparent region is
// not a scroll interceptor and has no background drawing of its own.
@interface YTMirrorFloatingSelectionBar : UIView
@end
@implementation YTMirrorFloatingSelectionBar
- (UIView *)hitTest:(CGPoint)point withEvent:(UIEvent *)event {
    UIView *hit=[super hitTest:point withEvent:event];
    return hit==self?nil:hit;
}
@end
static char MirrorPillStyleKey, MirrorPillStyleResultKey;
static char MirrorButtonSymbolKey, MirrorButtonMissingSymbolKey;
static const CGFloat MirrorFloatingSymbolSize=22, MirrorFloatingSymbolGap=8, MirrorFloatingClearPadding=16;
// All floating controls use native textButton. The Clear count is dynamic.
// When a system symbol is unavailable, keep the original accessible title.
static void MirrorSelectionSetContent(UIButton *button,NSString *symbol,NSString *title,NSString *fallback,NSString *accessibility) {
    if (!button) return;
    NSString *previous=objc_getAssociatedObject(button,&MirrorButtonSymbolKey);
    UIImage *image=[button imageForState:UIControlStateNormal];
    if (![previous isEqual:symbol] || (!image && ![objc_getAssociatedObject(button,&MirrorButtonMissingSymbolKey) boolValue])) {
        UIImageSymbolConfiguration *configuration=[UIImageSymbolConfiguration configurationWithPointSize:MirrorFloatingSymbolSize weight:UIImageSymbolWeightRegular];
        image=[[UIImage systemImageNamed:symbol withConfiguration:configuration] imageWithRenderingMode:UIImageRenderingModeAlwaysTemplate];
        [button setImage:image forState:UIControlStateNormal];
        objc_setAssociatedObject(button,&MirrorButtonSymbolKey,symbol,OBJC_ASSOCIATION_COPY_NONATOMIC);
        objc_setAssociatedObject(button,&MirrorButtonMissingSymbolKey,@(image==nil),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    NSString *display=image?title:fallback;
    NSString *current=[button titleForState:UIControlStateNormal] ?: @"";
    if (![current isEqual:display ?: @""]) [button setTitle:display.length?display:nil forState:UIControlStateNormal];
    button.accessibilityLabel=accessibility;
    // Leave native content insets and layout untouched.
}
static char MirrorToggleWidthKey;
static void MirrorConfigureToggle(UIButton *button,NSString *normal,NSString *selected) {
    [button setTitle:normal forState:UIControlStateNormal];
    [button setTitle:selected forState:UIControlStateSelected];
    [button setTitle:selected forState:UIControlStateSelected|UIControlStateHighlighted];
    button.accessibilityLabel=normal;
    // Measure both text states once, keeping the same native button and feedback.
    UIFont *font=[button.titleLabel.font fontWithSize:MirrorButtonFontSize] ?: [UIFont systemFontOfSize:MirrorButtonFontSize];
    CGFloat label=MAX([normal sizeWithAttributes:@{NSFontAttributeName:font}].width,
                      [selected sizeWithAttributes:@{NSFontAttributeName:font}].width);
    CGFloat floorWidth=MAX(MirrorButtonHeight,ceil(label)+MirrorButtonTextAllowance);
    button.selected=NO;
    CGFloat nativeNormal=[button sizeThatFits:CGSizeMake(240,MirrorButtonHeight)].width;
    button.selected=YES;
    CGFloat nativeSelected=[button sizeThatFits:CGSizeMake(240,MirrorButtonHeight)].width;
    button.selected=NO;
    CGFloat nativeWidth=MAX(nativeNormal,nativeSelected);
    if (!isfinite(nativeWidth) || nativeWidth>=240) nativeWidth=0;
    objc_setAssociatedObject(button,&MirrorToggleWidthKey,@(MAX(floorWidth,nativeWidth)),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
}
// Native textButton is retained, but its optional host shadow is explicitly off.
static void MirrorSelectionDisableShadow(UIButton *button) {
    SEL setter=NSSelectorFromString(@"setApplyBackgroundShadow:");
    NSMethodSignature *sig=[button methodSignatureForSelector:setter];
    if (MirrorMethodSignature(button,setter,3,'v') && [sig getArgumentTypeAtIndex:2][0]=='B')
        ((void(*)(id,SEL,BOOL))objc_msgSend)(button,setter,NO);
}
static BOOL MirrorSelectionApplyPill(UIButton *button, BOOL red, UIUserInterfaceStyle theme) {
    if (!button) return NO;
    Class cls=NSClassFromString(@"YTQTMButton");
    SEL setter=NSSelectorFromString(@"setForegroundColor:backgroundColor:");
    NSMethodSignature *sig=[button methodSignatureForSelector:setter];
    if (!cls || ![button isKindOfClass:cls] || !MirrorMethodSignature(button,setter,4,'v') ||
        [sig getArgumentTypeAtIndex:2][0]!='@' || [sig getArgumentTypeAtIndex:3][0]!='@') return NO;
    NSArray *key=@[@(theme),@(button.enabled)];
    if ([objc_getAssociatedObject(button,&MirrorPillStyleKey) isEqual:key])
        return [objc_getAssociatedObject(button,&MirrorPillStyleResultKey) boolValue];
    UIColor *foreground=UIColor.whiteColor;
    UIColor *background=red?[UIColor colorWithRed:1 green:0 blue:0.2 alpha:1]:[UIColor colorWithRed:22.0/255.0 green:137.0/255.0 blue:230.0/255.0 alpha:1];
    BOOL success=NO;
    @try {

        ((void (*)(id,SEL,id,id))objc_msgSend)(button,setter,foreground,background);
        // Preserve disabled foreground and existing native feedback behavior.
        [button setTitleColor:foreground forState:UIControlStateNormal];
        [button setTitleColor:foreground forState:UIControlStateSelected];
        [button setTitleColor:foreground forState:UIControlStateSelected|UIControlStateHighlighted];
        button.tintColor=foreground;
        UIFont *font=button.titleLabel.font;
        if (font && fabs(font.pointSize-MirrorButtonFontSize)>.01)
            button.titleLabel.font=[font fontWithSize:MirrorButtonFontSize];
        [button setTitleColor:UIColor.tertiaryLabelColor forState:UIControlStateDisabled];
        MirrorSelectionDisableShadow(button);
        success=YES;
    } @catch(NSException *error) {
    }
    objc_setAssociatedObject(button,&MirrorPillStyleKey,key,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    objc_setAssociatedObject(button,&MirrorPillStyleResultKey,@(success),OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    return success;
}
static void MirrorSelectionApplyFloatingStyle(YTMirrorSearchState *state) {
    UIUserInterfaceStyle theme=state.operationBar.traitCollection.userInterfaceStyle;
    BOOL a=MirrorSelectionApplyPill(state.selectionButton,NO,theme);
    BOOL b=MirrorSelectionApplyPill(state.selectAllButton,NO,theme);
    BOOL c=MirrorSelectionApplyPill(state.clearButton,YES,theme);
    state.floatingButtonsReady=a&&b&&c;
}
static CGFloat MirrorSelectionButtonWidth(UIButton *button) {
    NSNumber *toggleWidth=objc_getAssociatedObject(button,&MirrorToggleWidthKey);
    if (toggleWidth) return toggleWidth.doubleValue;
    CGSize size=[button sizeThatFits:CGSizeMake(240,MirrorButtonHeight)];
    CGFloat label=[button.currentTitle sizeWithAttributes:@{NSFontAttributeName:button.titleLabel.font ?: [UIFont systemFontOfSize:16]}].width;
    UIImage *image=[button imageForState:UIControlStateNormal];
    if (image) {
        CGFloat imageWidth=MAX(MirrorFloatingSymbolSize,image.size.width);
        // The previous fixed-width estimate omitted the host's 16-point margins.
        // Prefer its measured width, with an independently measured content floor.
        CGFloat intrinsic=button.intrinsicContentSize.width;
        CGFloat floorWidth=ceil(imageWidth+MirrorFloatingSymbolGap+ceil(label)+2*MirrorFloatingClearPadding);
        CGFloat nativeWidth=MAX(size.width,intrinsic>0 && isfinite(intrinsic)?intrinsic:0);
        if (!isfinite(nativeWidth) || nativeWidth>240) nativeWidth=0;
        return MAX(MirrorButtonHeight,MIN(240,MAX(nativeWidth,floorWidth)));
    }
    return MAX(44,MIN(240,MAX(size.width,ceil(label)+MirrorButtonTextAllowance)));
}
static void MirrorSelectionPositionButtons(YTMirrorSearchState *state) {
    if (!state.operationBar) return;
    UIView *bar=state.operationBar;
    CGRect b=bar.bounds, window=MirrorButtonWindowRect(bar);
    CGFloat h=MirrorButtonHeight;
    CGFloat right=MirrorButtonClamp(CGRectGetMaxX(window)-MirrorButtonSideInset,CGRectGetMinX(b)+44,CGRectGetMaxX(b));
    CGFloat left=MirrorButtonClamp(CGRectGetMinX(window)+MirrorButtonSideInset,CGRectGetMinX(b),CGRectGetMaxX(b)-44);
    CGFloat ry=MirrorButtonClamp(CGRectGetMaxY(window)-MirrorButtonBottomInset-h,CGRectGetMinY(b),CGRectGetMaxY(b)-h);
    CGFloat ly=MirrorButtonClamp(CGRectGetMaxY(window)-MirrorButtonBottomInset-h,CGRectGetMinY(b),CGRectGetMaxY(b)-h);
    CGFloat sw=MirrorSelectionButtonWidth(state.selectionButton);
    CGFloat select=MirrorSelectionButtonWidth(state.selectAllButton);
    CGFloat clear=MirrorSelectionButtonWidth(state.clearButton);
    // Preserve both toggle widths in normal operation; use less gap only if needed.
    CGFloat span=right-left;
    CGFloat gap=MirrorButtonClamp(MirrorButtonGap,0,MAX(0,span-sw-select-clear-8));
    if (span<sw+select+clear+gap+8) {
        // On very narrow windows reduce unused outer spacing before clipping text.
        left=CGRectGetMinX(b);
        right=CGRectGetMaxX(b);
        span=right-left;
        gap=MirrorButtonClamp(MirrorButtonGap,0,MAX(0,span-sw-select-clear-8));
    }
    sw=MIN(sw,MAX(44,span-44));
    select=MIN(select,MAX(44,span-sw-gap-44-8));
    clear=MIN(clear,MAX(44,span-sw-select-gap-8));
    NSArray<UIButton *> *buttons=@[state.selectionButton,state.selectAllButton,state.clearButton];
    CGRect frames[]={CGRectMake(right-sw,ry,sw,h),CGRectMake(right-sw-gap-select,ry,select,h),CGRectMake(left,ly,clear,h)};
    for (NSUInteger i=0;i<buttons.count;i++) {
        UIButton *button=buttons[i];
        if (!CGRectEqualToRect(button.frame,frames[i]) && CGAffineTransformIsIdentity(button.transform))
            button.frame=frames[i];
    }
}
static void MirrorSelectionUpdateBar(YTMirrorSearchState *state) {
    MirrorRefreshSearchPlaceholder(state);
    NSUInteger count=state.selectedIDs.count;
    NSSet *visible=MirrorSelectionVisibleIDs(state);
    BOOL all=state.selecting && visible.count && [visible isSubsetOfSet:state.selectedIDs ?: [NSSet set]];
    state.selectionButton.hidden=NO;
    BOOL canSelect=state.selecting || RememberedVideos().count>0;
    if (state.selectionButton.enabled!=canSelect) state.selectionButton.enabled=canSelect;
    state.selectAllButton.hidden=!state.selecting;
    BOOL canSelectAll=state.selecting && visible.count>0;
    if (state.selectAllButton.enabled!=canSelectAll) state.selectAllButton.enabled=canSelectAll;
    state.clearButton.hidden=!state.selecting || count==0;
    BOOL canClear=state.selecting && count>0;
    if (state.clearButton.enabled!=canClear) state.clearButton.enabled=canClear;
    NSString *clearTitle=[NSString stringWithFormat:@"清除 %lu",(unsigned long)count];
    NSString *countTitle=[NSString stringWithFormat:@"%lu",(unsigned long)count];
    MirrorSelectionSetContent(state.clearButton,@"trash.fill",countTitle,clearTitle,clearTitle);
    // Apply colors before changing state; cache excludes the current title.
    MirrorSelectionApplyFloatingStyle(state);
    if (state.selectionButton.selected!=state.selecting) state.selectionButton.selected=state.selecting;
    if (state.selectAllButton.selected!=all) state.selectAllButton.selected=all;
    state.selectionButton.accessibilityLabel=state.selecting?@"退出":@"选择";
    state.selectAllButton.accessibilityLabel=all?@"取消全选":@"全选";
    MirrorSelectionPositionButtons(state);
}
static void MirrorSelectionRow(YTMirrorNativeRow *row) {
    YTMirrorSearchState *state=MirrorSelectionState(row.settings);
    UIView *container=row.grid.superview;
    if (!container) return;
    if (!state.selecting || !MirrorGridIsCurrent(row)) {
        if (row.selectionOverlay) {
            if (row.selectionFeedbackGesture) row.selectionFeedbackGesture.enabled=row.selectionFeedbackWasEnabled;
            row.selectionFeedbackGesture=nil;
            [row.selectionOverlay removeFromSuperview]; row.selectionOverlay=nil;
            [row.selectionMark removeFromSuperview]; row.selectionMark=nil;
            row.grid.userInteractionEnabled=YES;
            row.grid.frame=container.bounds;
            [row.grid setNeedsLayout];
        }
        return;
    }
    row.grid.userInteractionEnabled=NO;
    CGRect frame=container.bounds;
    CGFloat leading=56;
    CGRect gridFrame=CGRectMake(CGRectGetMinX(frame)+leading,CGRectGetMinY(frame),MAX(0,CGRectGetWidth(frame)-leading),CGRectGetHeight(frame));
    if (!CGRectEqualToRect(row.grid.frame,gridFrame)) row.grid.frame=gridFrame;
    if (!row.selectionOverlay) {
        row.selectionOverlay=[UIButton buttonWithType:UIButtonTypeCustom];
        row.selectionOverlay.backgroundColor=UIColor.clearColor;
        row.selectionOverlay.adjustsImageWhenHighlighted=NO;
        [row.selectionOverlay addTarget:row action:@selector(selectTapped:) forControlEvents:UIControlEventTouchUpInside];
        [container addSubview:row.selectionOverlay];
        // The outer settings cell owns a separate native feedback gesture.
        // Suspend only that class while the transparent selection overlay owns taps.
        id feedback=MirrorReadObjectIvar(row.cell,"_touchFeedbackController");
        id gesture=MirrorReadObjectIvar(feedback,"_gestureRecognizer");
        Class feedbackGesture=NSClassFromString(@"YTTouchFeedbackGestureRecognizer");
        if (feedbackGesture && [gesture isKindOfClass:feedbackGesture] && [gesture isKindOfClass:UIGestureRecognizer.class]) {
            row.selectionFeedbackGesture=gesture;
            row.selectionFeedbackWasEnabled=row.selectionFeedbackGesture.enabled;
            row.selectionFeedbackGesture.enabled=NO;
        }
        if ([row.cell isKindOfClass:UICollectionViewCell.class]) [(UICollectionViewCell *)row.cell setHighlighted:NO];
    }
    BOOL checked=[state.selectedIDs containsObject:row.videoID];
    NSString *marker=checked?@"YTMirror.Selected":@"YTMirror.Unselected";
    if (![row.selectionMark.accessibilityIdentifier isEqual:marker]) {
        [row.selectionMark removeFromSuperview];
        // A native system image is a temporary reliable indicator while the
        // real YouTube checkbox interface is being identified.
        UIImageSymbolConfiguration *config=[UIImageSymbolConfiguration configurationWithPointSize:22 weight:UIImageSymbolWeightRegular];
        UIImage *image=[UIImage systemImageNamed:checked?@"checkmark.circle.fill":@"circle" withConfiguration:config];
        UIImageView *icon=[[UIImageView alloc] initWithImage:image];
        icon.contentMode=UIViewContentModeScaleAspectFit;
        icon.tintColor=checked?UIColor.systemBlueColor:(state.field.textColor ?: UIColor.secondaryLabelColor);
        icon.accessibilityIdentifier=marker;
        icon.userInteractionEnabled=NO;
        row.selectionMark=icon;
        [container addSubview:icon];
    }
    row.selectionMark.frame=CGRectMake((leading-24)/2,(CGRectGetHeight(frame)-24)/2,24,24);
    row.selectionOverlay.frame=frame;
    row.selectionOverlay.accessibilityLabel=MirrorRecords()[row.videoID][@"title"] ?: @"视频";
    row.selectionOverlay.accessibilityTraits=UIAccessibilityTraitButton|(checked?UIAccessibilityTraitSelected:0);
    [container bringSubviewToFront:row.selectionOverlay];
    // An inert mark above the touch overlay cannot suppress or steal taps.
    [container bringSubviewToFront:row.selectionMark];
}
static void MirrorSelectionRefresh(YTMirrorSearchState *state) {
    for (UIView *cell in MirrorGridVisibleCells.allObjects) {
        YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
        if (row.settings==state.settings) MirrorSelectionRow(row);
    }
    MirrorSelectionUpdateBar(state);
}
static void MirrorSelectionToggleRow(YTMirrorNativeRow *row) {
    YTMirrorSearchState *state=MirrorSelectionState(row.settings);
    if (!state.selecting || !MirrorGridIsCurrent(row) || ![MirrorSelectionVisibleIDs(state) containsObject:row.videoID]) return;
    if ([state.selectedIDs containsObject:row.videoID]) [state.selectedIDs removeObject:row.videoID];
    else [state.selectedIDs addObject:row.videoID];
    MirrorSelectionRefresh(state);
}
static void MirrorSelectionReconcile(YTMirrorSearchState *state) {
    if (state.selecting) [state.selectedIDs intersectSet:MirrorSelectionVisibleIDs(state)];
    MirrorSelectionRefresh(state);
}
static void MirrorSelectionEnd(YTMirrorSearchState *state) {
    state.selecting=NO; [state.selectedIDs removeAllObjects];
    MirrorSelectionRefresh(state);
}
static char MirrorSwipeScrollTargetKey;
static void MirrorSelectionDetach(YTMirrorSearchState *state) {
    MirrorSelectionEnd(state);
    id actions=objc_getAssociatedObject(state,&MirrorSwipeScrollTargetKey);
    if (actions) [state.list.panGestureRecognizer removeTarget:actions action:@selector(dismissSwipeOnScroll:)];
    objc_setAssociatedObject(state,&MirrorSwipeScrollTargetKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    [state.swipeDismissTap.view removeGestureRecognizer:state.swipeDismissTap]; state.swipeDismissTap=nil;
    [state.operationBar removeFromSuperview];
}
static void MirrorSelectionConfirm(YTMirrorSearchState *state) {
    if (!state.selecting || state.busy || !MirrorSearchSection(state.settings,NULL)) return;
    NSMutableSet *visibleSelection=[state.selectedIDs mutableCopy];
    [visibleSelection intersectSet:MirrorSelectionVisibleIDs(state)];
    NSArray<NSString *> *ids=visibleSelection.allObjects;
    if (!ids.count) return;
    NSMutableDictionary *tokens=[NSMutableDictionary dictionary];
    for (NSString *vid in ids) tokens[vid]=MirrorRecords()[vid][@"token"] ?: NSNull.null;
    UIViewController *owner=state.settings;
    while (owner.parentViewController && ![owner.parentViewController isKindOfClass:UINavigationController.class])
        owner=owner.parentViewController;
    if (!owner.viewIfLoaded.window || owner.presentedViewController) return;
    [state.field resignFirstResponder];
    UIAlertController *alert=[UIAlertController alertControllerWithTitle:@"清除所选镜像记忆？"
        message:[NSString stringWithFormat:@"将清除 %lu 个视频的镜像记忆。",(unsigned long)ids.count]
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"取消" style:UIAlertActionStyleCancel handler:nil]];
    __weak YTMirrorSearchState *weak=state;
    [alert addAction:[UIAlertAction actionWithTitle:@"清除" style:UIAlertActionStyleDestructive handler:^(__unused UIAlertAction *action) {
        YTMirrorSearchState *s=weak;
        if (!s || s!=MirrorSelectionState(s.settings) || !s.selecting || !MirrorSearchSection(s.settings,NULL)) return;
        NSMutableArray *valid=[NSMutableArray array];
        for (NSString *vid in ids) {
            id token=MirrorRecords()[vid][@"token"] ?: NSNull.null;
            if (IsVideoRemembered(vid) && [token isEqual:tokens[vid]]) [valid addObject:vid];
        }
        if (!valid.count) return;
        // Same local persistence path as single removal; do not touch mirror state.
        MirrorGridDeleting=YES;
        @try { MirrorForget(valid); MirrorSyncMemoryBadges(); }
        @finally { MirrorGridDeleting=NO; }
        s.forceRefresh=YES;
        [s applyQuery];
        for (NSString *key in MirrorGridItemIDs.allKeys.copy)
            if ([valid containsObject:MirrorGridItemIDs[key]]) {
                [MirrorNativeCoverIDs removeObjectForKey:key];
                [MirrorGridItemIDs removeObjectForKey:key];
            }
        for (NSString *vid in valid) {
            id token=tokens[vid];
            if ([token isKindOfClass:NSString.class]) {
                [MirrorNativeCoverCache removeObjectForKey:token];
                [MirrorNativeCoverAttempts removeObject:token];
            }
        }
        [MirrorGridHeightCache removeAllObjects];
        MirrorSelectionEnd(s);
        if (s.forceRefresh) { MirrorReloadNativeMemory(s.settings); s.forceRefresh=NO; }
    }]];
    [owner presentViewController:alert animated:YES completion:nil];
}
@interface YTMirrorSelectionActions : NSObject <UIGestureRecognizerDelegate>
@property(nonatomic,weak) YTMirrorSearchState *state;
- (void)selectPressed:(id)sender;
- (void)selectAllPressed:(id)sender;
- (void)clearPressed:(id)sender;
- (void)dismissSwipeTapped:(UITapGestureRecognizer *)gesture;
- (void)dismissSwipeOnScroll:(UIPanGestureRecognizer *)pan;
@end
@implementation YTMirrorSelectionActions
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldReceiveTouch:(UITouch *)touch {
    YTMirrorSearchState *s=self.state;
    if (gesture!=s.swipeDismissTap || s.selecting || !s.operationBar.superview) return NO;
    NSArray<YTMirrorNativeRow *> *rows=MirrorExpandedMemoryRows(s);
    if (!rows.count) return NO;
    BOOL startedOnExpanded=NO;
    for (YTMirrorNativeRow *row in rows) {
        if (MirrorTouchInClearAction(row,touch)) return NO;
        if (row.cell && (touch.view==row.cell || [touch.view isDescendantOfView:row.cell] ||
            CGRectContainsPoint(row.cell.bounds,[touch locationInView:row.cell]))) startedOnExpanded=YES;
    }
    if (touch.view==s.list || [touch.view isDescendantOfView:s.list]) {
        // The host consumes the first touch while its list pan is disabled.
        // Finish only that native dismissal for touches outside the expanded card.
        // Defer to the next main-queue turn so the host completes touch admission;
        // no timer, recognizer, scroll permission or offset is changed.
        if (!startedOnExpanded && !s.list.panGestureRecognizer.enabled) {
            __weak YTMirrorSearchState *weakState=s;
            dispatch_async(dispatch_get_main_queue(), ^{
                YTMirrorSearchState *current=weakState;
                if (!current || current.selecting || current!=MirrorSelectionState(current.settings)) return;
                MirrorCloseMemorySwipes(current,@"outside first touch");
            });
        }
    }
    // The floating Select control closes the rows itself before enabling selection.
    if (touch.view==s.selectionButton || [touch.view isDescendantOfView:s.selectionButton]) return NO;
    return YES;
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)gesture shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)other {
    return gesture==self.state.swipeDismissTap || other==self.state.swipeDismissTap;
}
- (void)dismissSwipeTapped:(UITapGestureRecognizer *)gesture {
    YTMirrorSearchState *s=self.state;
    if (gesture!=s.swipeDismissTap || gesture.state!=UIGestureRecognizerStateRecognized || s.selecting) return;
    MirrorCloseMemorySwipes(s,@"tap");
}
// Observe the collection's existing scroll pan; no additional recognizer,
// content offset mutation, cancellation, or custom closing animation.
- (void)dismissSwipeOnScroll:(UIPanGestureRecognizer *)pan {
    YTMirrorSearchState *s=self.state;
    if (!s || pan!=s.list.panGestureRecognizer || s.selecting) return;
    if (pan.state==UIGestureRecognizerStateBegan) {
        s.didCloseOnVerticalPan=NO;
    }
    if (pan.state==UIGestureRecognizerStateEnded || pan.state==UIGestureRecognizerStateCancelled ||
        pan.state==UIGestureRecognizerStateFailed) { s.didCloseOnVerticalPan=NO; return; }
    if (s.didCloseOnVerticalPan || (pan.state!=UIGestureRecognizerStateBegan && pan.state!=UIGestureRecognizerStateChanged)) return;
    CGPoint t=[pan translationInView:s.list];
    CGPoint v=[pan velocityInView:s.list];
    if (!(fabs(t.y)>fabs(t.x) && fabs(t.y)>=3) && !(fabs(v.y)>fabs(v.x) && fabs(v.y)>30)) return;
    // If the native option has already closed everything, this is a no-op.
    if (!MirrorExpandedMemoryRows(s).count) return;
    s.didCloseOnVerticalPan=YES;
    MirrorCloseMemorySwipes(s,@"vertical scroll");
}
- (void)selectPressed:(id)sender {
    YTMirrorSearchState *s=self.state;
    if (s!=MirrorSelectionState(s.settings) || s.busy || !MirrorSearchSection(s.settings,NULL)) return;
    if (sender!=s.selectionButton) return;
    if (s.selecting) { MirrorSelectionEnd(s); return; }
    MirrorCloseMemorySwipes(s,@"selection");
    s.selecting=YES; s.selectedIDs=[NSMutableSet set];
    [s.field resignFirstResponder];
    MirrorSelectionRefresh(s);
}
- (void)selectAllPressed:(id)sender {
    YTMirrorSearchState *s=self.state;
    if (!s.selecting || sender!=s.selectAllButton || s!=MirrorSelectionState(s.settings) ||
        s.busy || !MirrorSearchSection(s.settings,NULL)) return;
    NSSet *visible=MirrorSelectionVisibleIDs(s);
    if ([visible isSubsetOfSet:s.selectedIDs]) [s.selectedIDs removeAllObjects];
    else [s.selectedIDs unionSet:visible];
    MirrorSelectionRefresh(s);
}
- (void)clearPressed:(id)sender { MirrorSelectionConfirm(self.state); }
@end
static char MirrorSelectionActionsKey;
static UIButton *MirrorSelectionButton(YTMirrorSearchState *state,NSString *title,NSString *action,id target) {
    Class cls=NSClassFromString(@"YTQTMButton");
    UIButton *button=nil;
    SEL factory=NSSelectorFromString(@"textButton");
    @try { if (MirrorMethodSignature(cls,factory,2,'@')) {
        id candidate=((id (*)(id,SEL))objc_msgSend)(cls,factory);
        if ([candidate isKindOfClass:UIButton.class]) button=candidate;
    } } @catch (__unused NSException *error) {}
    if (!button) button=[UIButton buttonWithType:UIButtonTypeSystem];
    [button setTitle:title forState:UIControlStateNormal];
    if (button.titleLabel.font) button.titleLabel.font=[button.titleLabel.font fontWithSize:MirrorButtonFontSize];
    UIColor *tint=[action isEqual:@"clearPressed:"]?UIColor.systemRedColor:UIColor.systemBlueColor;
    [button setTitleColor:tint forState:UIControlStateNormal];
    [button setTitleColor:UIColor.tertiaryLabelColor forState:UIControlStateDisabled];
    [button addTarget:target action:NSSelectorFromString(action) forControlEvents:UIControlEventTouchUpInside];
    return button;
}
static void MirrorSelectionLayout(YTMirrorSearchState *state,UIView *container,CGRect frame) {
    if (!state.operationBar) {
        YTMirrorSelectionActions *actions=[YTMirrorSelectionActions new]; actions.state=state;
        objc_setAssociatedObject(state,&MirrorSelectionActionsKey,actions,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        state.selectionButton=MirrorSelectionButton(state,@"选择",@"selectPressed:",actions);
        state.selectAllButton=MirrorSelectionButton(state,@"全选",@"selectAllPressed:",actions);
        state.clearButton=MirrorSelectionButton(state,@"清除 0",@"clearPressed:",actions);

        MirrorConfigureToggle(state.selectionButton,@"选择",@"退出");
        MirrorConfigureToggle(state.selectAllButton,@"全选",@"取消");
        UIView *bar=[[YTMirrorFloatingSelectionBar alloc] initWithFrame:frame];
        bar.backgroundColor=UIColor.clearColor;
        bar.clipsToBounds=NO;
        [bar addSubview:state.selectionButton];
        [bar addSubview:state.selectAllButton];
        [bar addSubview:state.clearButton];
        [container addSubview:bar]; state.operationBar=bar;
        UITapGestureRecognizer *dismissTap=[[UITapGestureRecognizer alloc] initWithTarget:actions action:@selector(dismissSwipeTapped:)];
        dismissTap.delegate=actions; dismissTap.cancelsTouchesInView=NO;
        dismissTap.delaysTouchesBegan=NO; dismissTap.delaysTouchesEnded=NO;
        [container addGestureRecognizer:dismissTap]; state.swipeDismissTap=dismissTap;
        [state.list.panGestureRecognizer addTarget:actions action:@selector(dismissSwipeOnScroll:)];
        objc_setAssociatedObject(state,&MirrorSwipeScrollTargetKey,actions,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    }
    state.operationBar.hidden=NO;
    if (!CGRectEqualToRect(state.operationBar.frame,frame)) state.operationBar.frame=frame;
    if ([container.subviews indexOfObjectIdenticalTo:state.operationBar]<[container.subviews indexOfObjectIdenticalTo:state.list])
        [container bringSubviewToFront:state.operationBar];
    MirrorSelectionUpdateBar(state);
}
