// Keep YouTube's settings section and navigation. The settings cell contains
// a real, independently constructed native video view instead of its standard
// title/description/thumbnail content. Never bind a history renderer.
static void MirrorReloadNativeMemory(id settings);
static void MirrorRefreshAfterLastRemoval(UIViewController *settings);
static void MirrorRefreshMemoryCount(UIViewController *settings);
static NSMutableDictionary<NSString *, NSString *> *MirrorGridItemIDs;
static NSCache<NSString *, NSNumber *> *MirrorGridHeightCache;
static __weak UIViewController *MirrorGridSettings;
static NSHashTable<UIView *> *MirrorGridVisibleCells;
static char MirrorGridCellKey, MirrorGridOwnedKey;
static BOOL MirrorGridActionInstalled, MirrorGridDeleting, MirrorGridReloadScheduled;


@class YTMirrorNativeRow;
static BOOL MirrorSelectionEnabled(UIViewController *settings);
static void MirrorSelectionRow(YTMirrorNativeRow *row);
static void MirrorSelectionToggleRow(YTMirrorNativeRow *row);
@interface YTMirrorNativeRow : NSObject
@property(nonatomic,strong) UIButton *selectionOverlay;
@property(nonatomic,strong) UIView *selectionMark;
@property(nonatomic,weak) UIGestureRecognizer *selectionFeedbackGesture;
@property(nonatomic) BOOL selectionFeedbackWasEnabled;
- (void)selectTapped:(id)sender;
@property(nonatomic, weak) UIView *cell;
@property(nonatomic, weak) UIViewController *settings;
@property(nonatomic, strong) UIView *grid;
@property(nonatomic, strong) id entry;
@property(nonatomic, copy) NSString *marker;
@property(nonatomic, copy) NSString *videoID;
@property(nonatomic, copy) NSString *token;
@property(nonatomic, strong) NSMapTable<UIView *, NSNumber *> *hiddenViews;
@property(nonatomic, weak) UIView *posterView;
@property(nonatomic, strong) UIImage *posterSource;
@property(nonatomic, strong) id posterOutput;
@property(nonatomic) BOOL deleting;
@end
@implementation YTMirrorNativeRow
- (void)selectTapped:(id)sender { if (sender==self.selectionOverlay) MirrorSelectionToggleRow(self); }
@end

static BOOL MirrorGridIsCurrent(YTMirrorNativeRow *row) {
    if (!row || !row.cell || !row.settings || !row.grid || !row.grid.superview ||
        ![row.cell.accessibilityIdentifier isEqual:row.marker] ||
        objc_getAssociatedObject(row.cell,&MirrorGridCellKey) != row ||
        ![MirrorGridItemIDs[row.marker] isEqual:row.videoID] ||
        Get(row.grid,@"entry") != row.entry || !IsVideoRemembered(row.videoID)) return NO;
    NSString *token = MirrorRecords()[row.videoID][@"token"];
    return row.token ? [row.token isEqual:token] : token == nil;
}

static void MirrorNativeGridReset(UIView *cell) {
    YTMirrorNativeRow *row = objc_getAssociatedObject(cell,&MirrorGridCellKey);
    if (!row) return;
    // Keep the ownership marker on the detached grid so a late callback
    // cannot accidentally fall through to the host handler.
    objc_setAssociatedObject(cell,&MirrorGridCellKey,nil,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    if (row.selectionFeedbackGesture) row.selectionFeedbackGesture.enabled=row.selectionFeedbackWasEnabled;
    [row.selectionOverlay removeFromSuperview];
    [row.selectionMark removeFromSuperview];
    [row.grid removeFromSuperview];
    for (UIView *view in row.hiddenViews.keyEnumerator)
        view.hidden = [[row.hiddenViews objectForKey:view] boolValue];
    [MirrorGridVisibleCells removeObject:cell];
}

// Use the actual UICollectionView-owning controller, not the outer settings host.
static id MirrorGridReloadController(id settings, UICollectionView *list, id section) {
    id controller=Get(settings,@"collectionViewController");
    if (!controller || !section || Get(controller,@"collectionView")!=list ||
        Get(section,@"sectionControllerDelegate")!=controller) return nil;
    NSArray *sections=Get(controller,@"sectionControllers");
    SEL reload=NSSelectorFromString(@"reloadSectionController:");
    Method method=class_getInstanceMethod([controller class],reload);
    if (![sections isKindOfClass:NSArray.class] ||
        [sections indexOfObjectIdenticalTo:section]==NSNotFound ||
        !method || !MirrorMethodSignature(controller,reload,3,'v') ||
        !IsObjectArgument(method,2)) return nil;
    return controller;
}
static BOOL MirrorGridReloadSection(id settings, UICollectionView *list, id section) {
    @try {
        id controller=MirrorGridReloadController(settings,list,section);
        if (!controller) return NO;
        SEL reload=NSSelectorFromString(@"reloadSectionController:");
        ((void (*)(id,SEL,id))objc_msgSend)(controller,reload,section);
        return YES;
    } @catch (NSException *error) {
        return NO;
    }
}
static id MirrorGridSectionForRow(YTMirrorNativeRow *row, UICollectionView *list, id __autoreleasing *itemOut) {
    if (itemOut) *itemOut=nil;
    if (!MirrorGridIsCurrent(row) || !list || ![row.cell isKindOfClass:UICollectionViewCell.class]) return nil;
    @try {
        id controller=Get(row.settings,@"collectionViewController");
        if (!controller || Get(controller,@"collectionView")!=list) return nil;
        NSIndexPath *index=[list indexPathForCell:(UICollectionViewCell *)row.cell];
        NSArray *sections=Get(controller,@"sectionControllers");
        if (!index || ![sections isKindOfClass:NSArray.class] || index.section>=sections.count) return nil;
        id section=sections[index.section];
        Class sectionClass=NSClassFromString(@"YTSettingsSectionController");
        if (!sectionClass || ![section isKindOfClass:sectionClass]) return nil;
        NSArray *items=Get(section,@"items");
        if (![items isKindOfClass:NSArray.class] || index.item>=items.count ||
            index.section>=list.numberOfSections ||
            [list numberOfItemsInSection:index.section]!=(NSInteger)items.count) return nil;
        id item=items[index.item];
        if (![Get(item,@"accessibilityIdentifier") isEqual:row.marker] ||
            ![MirrorGridItemIDs[row.marker] isEqual:row.videoID]) return nil;
        // Exactly one matching item; never operate on an unrelated section.
        NSUInteger matches=0;
        for (id candidate in items)
            if ([Get(candidate,@"accessibilityIdentifier") isEqual:row.marker]) matches++;
        SEL remove=NSSelectorFromString(@"removeItem:");
        Method method=class_getInstanceMethod([section class],remove);
        if (matches!=1 || !method || !MirrorMethodSignature(section,remove,3,'v') ||
            !IsObjectArgument(method,2) || !MirrorGridReloadController(row.settings,list,section)) return nil;
        if (itemOut) *itemOut=item;
        return section;
    } @catch (NSException *error) {
        return nil;
    }
}

// Call only the observed section-model removal method. No direct collection
// deletion, guessed delegate callback, or second removal is issued.
static BOOL MirrorGridRemoveNativeItem(id section,id item) {
    if (!section || !item) return NO;
    SEL remove=NSSelectorFromString(@"removeItem:");
    NSArray *before=Get(section,@"items");
    if (![before isKindOfClass:NSArray.class] || [before indexOfObjectIdenticalTo:item]==NSNotFound) return NO;
    NSUInteger count=before.count;
    @try {
        ((void (*)(id,SEL,id))objc_msgSend)(section,remove,item);
    } @catch (NSException *error) {
    }
    NSArray *after=Get(section,@"items");
    BOOL absent=[after isKindOfClass:NSArray.class] && [after indexOfObjectIdenticalTo:item]==NSNotFound;
    BOOL success=absent && after.count+1==count;
    // Do not issue a second mutation if the host model changed unexpectedly.
    return success;
}

static void MirrorGridNormalizeFeedback(YTMirrorNativeRow *row) {
    if (!row.grid || ![objc_getAssociatedObject(row.grid,&MirrorGridOwnedKey) boolValue]) return;
    id controller=MirrorReadObjectIvar(row.grid,"_touchFeedbackController");
    Class cls=NSClassFromString(@"YTTouchFeedbackController");
    if (!controller || !cls || ![controller isKindOfClass:cls]) {
        return;
    }
    SEL get=NSSelectorFromString(@"touchFeedbackInsets"), set=NSSelectorFromString(@"setTouchFeedbackInsets:");
    NSMethodSignature *getter=[controller methodSignatureForSelector:get];
    NSMethodSignature *setter=[controller methodSignatureForSelector:set];
    if (getter.numberOfArguments!=2 || strcmp(getter.methodReturnType,@encode(UIEdgeInsets))!=0 ||
        setter.numberOfArguments!=3 || setter.methodReturnType[0]!='v' ||
        strcmp([setter getArgumentTypeAtIndex:2],@encode(UIEdgeInsets))!=0) {
        return;
    }
    @try {
        UIEdgeInsets old=((UIEdgeInsets (*)(id,SEL))objc_msgSend)(controller,get);
        if (UIEdgeInsetsEqualToEdgeInsets(old,UIEdgeInsetsZero)) {
            return;
        }
        ((void (*)(id,SEL,UIEdgeInsets))objc_msgSend)(controller,set,UIEdgeInsetsZero);
    } @catch (__unused NSException *error) {
    }
}

static void MirrorGridConfigureVerticalExit(UIView *slide) {
    // Preserve the verified native vertical-dismiss option.
    SEL setter=NSSelectorFromString(@"setShouldExitActionConfirmationModeOnVerticalSwipe:");
    NSMethodSignature *sig=[slide methodSignatureForSelector:setter];
    @try {
        if (MirrorMethodSignature(slide,setter,3,'v') && [sig getArgumentTypeAtIndex:2][0]=='B')
            ((void(*)(id,SEL,BOOL))objc_msgSend)(slide,setter,YES);
    } @catch (__unused NSException *error) {}
}
static BOOL MirrorInstallGridAction(void) {
    if (MirrorGridActionInstalled) return YES;
    Class cls = NSClassFromString(@"YTGridVideoView");
    SEL action = NSSelectorFromString(@"didPressSwipeToRevealButton:");
    Method method = cls ? class_getInstanceMethod(cls,action) : NULL;
    if (!MirrorHookSignature(method,3,'v') || !IsObjectArgument(method,2)) return NO;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^(UIView *grid,id sender) {
        // Every ordinary YouTube card continues to use its unmodified action.
        if (![objc_getAssociatedObject(grid,&MirrorGridOwnedKey) boolValue]) {
            ((void (*)(id,SEL,id))original)(grid,action,sender);
            return;
        }
        UIView *cell = grid.superview;
        while (cell && !objc_getAssociatedObject(cell,&MirrorGridCellKey)) cell=cell.superview;
        YTMirrorNativeRow *row = objc_getAssociatedObject(cell,&MirrorGridCellKey);
        UIView *slide = MirrorFindNamedView(grid,@"YTSlideForActionsView",0);
        if (!NSThread.isMainThread || !MirrorGridIsCurrent(row) || row.grid != grid ||
            row.deleting || MirrorSelectionEnabled(row.settings) || !grid.window || !Yes(slide,@"isExpanded") ||
            sender != Get(grid,@"swipeToRevealButton")) {
            return;
        }
        row.deleting = YES;
        SEL exit = NSSelectorFromString(@"exitActionConfirmationMode");
        if (MirrorMethodSignature(slide,exit,2,'v'))
            ((void (*)(id,SEL))objc_msgSend)(slide,exit);
        // Release the native UIControl dispatch before mutating its list.
        dispatch_async(dispatch_get_main_queue(), ^{
            if (!MirrorGridIsCurrent(row)) { row.deleting=NO; return; }
            UIViewController *settings = row.settings;
            UICollectionView *list=MirrorFindCollectionView(row.cell);
            id item=nil;
            id section=MirrorGridSectionForRow(row,list,&item);
            if (MirrorGridDeleting || !section || !item) {
                row.deleting=NO;
                return;
            }
            BOOL lastVisible=[Get(section,@"items") count]==1;
            MirrorGridDeleting = YES;
            MirrorForget(@[row.videoID]);
            MirrorSyncMemoryBadges();
            {
                // Keep the remaining mappings stable, including legacy rows.
                // Only this plugin-owned item is removed from the active section.
                [MirrorGridItemIDs removeObjectForKey:row.marker];
                [MirrorNativeCoverIDs removeObjectForKey:row.marker];
                if (row.token) {
                    [MirrorNativeCoverCache removeObjectForKey:row.token];
                    [MirrorNativeCoverAttempts removeObject:row.token];
                }
                // Keep a real empty-state row when the last visible item disappears.
                // Reuse the search replacement path instead of leaving an empty section.
                if (lastVisible) {
                    MirrorGridDeleting=NO;
                    MirrorRefreshAfterLastRemoval(settings);
                    return;
                }
                if (MirrorGridRemoveNativeItem(section,item))
                    MirrorGridReloadSection(settings,list,section);
            }
            MirrorGridDeleting = NO;
        });
    });
    InstallHook(cls,action,method,hook);
    MirrorGridActionInstalled = YES;
    return YES;
}

static void MirrorGridBeginItems(UIViewController *settings) {
    MirrorInstallGridAction();
    if (!MirrorGridItemIDs) {
        MirrorGridItemIDs = [NSMutableDictionary dictionary];
        MirrorGridVisibleCells = [NSHashTable weakObjectsHashTable];
        [NSNotificationCenter.defaultCenter addObserverForName:MirrorInfoChanged object:nil queue:NSOperationQueue.mainQueue
            usingBlock:^(__unused NSNotification *note) {
                MirrorRefreshMemoryCount(MirrorGridSettings);
                if (MirrorGridDeleting || MirrorGridReloadScheduled) return;
                // Do not reload unrelated settings or an off-screen page.
                BOOL visible = NO;
                for (UIView *cell in MirrorGridVisibleCells.allObjects)
                    if (cell.window && !cell.hidden) { visible=YES; break; }
                if (!visible) return;
                MirrorGridReloadScheduled=YES;
                dispatch_async(dispatch_get_main_queue(), ^{
                    MirrorGridReloadScheduled=NO;
                    UIViewController *host = MirrorGridSettings;
                    if (host && host.viewIfLoaded.window) MirrorReloadNativeMemory(host);
                });
            }];
    }
    [MirrorGridItemIDs removeAllObjects];
    if (!MirrorGridHeightCache) {
        MirrorGridHeightCache=[NSCache new];
        MirrorGridHeightCache.countLimit=512;
    }
    [MirrorGridHeightCache removeAllObjects];
    MirrorGridSettings = settings;
}

// Measure the same native renderer (including the swipe action) that the row
// will bind. Cache only heights, not reusable native renderer/view instances.
static CGFloat MirrorNativeGridPreferredHeight(id item, CGFloat width) {
    if (!NSThread.isMainThread || width<240 || !isfinite(width)) return 0;
    NSString *marker=Get(item,@"accessibilityIdentifier");
    if (![marker isKindOfClass:NSString.class]) return 0;
    NSString *videoID=MirrorGridItemIDs[marker];
    if (!videoID) return 0;
    NSString *key=[NSString stringWithFormat:@"%@/%.2f",marker,width];
    NSNumber *cached=[MirrorGridHeightCache objectForKey:key];
    if (cached) return cached.doubleValue;
    CGFloat height=0;
    @try {
        Class cls=NSClassFromString(@"YTGridVideoView");
        SEL measure=NSSelectorFromString(@"preferredHeightForWidth:entry:");
        NSMethodSignature *signature=[cls methodSignatureForSelector:measure];
        if (MirrorMethodSignature(cls,measure,4,'d') &&
            strcmp([signature getArgumentTypeAtIndex:2],@encode(CGFloat))==0 &&
            [signature getArgumentTypeAtIndex:3][0]=='@') {
            NSMutableDictionary *fields=[(MirrorRecords()[videoID] ?: @{}) mutableCopy];
            if (![fields[@"title"] isKindOfClass:NSString.class] || ![fields[@"title"] length])
                fields[@"title"]=@"视频信息未记录";
            id entry=MirrorCreateVideoRenderer(fields,videoID);
            if (entry && MirrorAppendClearAction(entry,nil)) {
                CGFloat proposed=((CGFloat (*)(id,SEL,CGFloat,id))objc_msgSend)(cls,measure,width,entry);
                if (isfinite(proposed) && proposed>=30 && proposed<=400) height=proposed;
            }
        }
    } @catch (NSException *error) {
    }
    [MirrorGridHeightCache setObject:@(height) forKey:key];
    return height;
}
static void MirrorGridPoster(YTMirrorNativeRow *row, NSDictionary *record) {
    NSString *token = record[@"token"];
    if (![token isKindOfClass:NSString.class]) return;
    UIImage *image = [MirrorNativeCoverCache objectForKey:token];
    if (!image) {
        image = MirrorLocalPoster(record);
        if (image) [MirrorNativeCoverCache setObject:image forKey:token];
    }
    if (MirrorPosterNeedsFetch(record,image) && ![MirrorNativeCoverAttempts containsObject:token]) {
        [MirrorNativeCoverAttempts addObject:token];
        MirrorFetchPoster(row.videoID);
    }
    if (!image) return;
    UIView *view = MirrorFindVisibleThumbnailImage(row.grid);
    SEL setImage = NSSelectorFromString(@"setImage:animated:");
    if (!MirrorMethodSignature(view,setImage,4,'v')) return;
    if (row.posterView==view && row.posterSource==image && Get(view,@"image")==row.posterOutput) return;
    @try {
        ((void (*)(id,SEL,id,BOOL))objc_msgSend)(view,setImage,image,NO);
        row.posterView=view; row.posterSource=image; row.posterOutput=Get(view,@"image");
    } @catch (__unused NSException *error) {}
}

static BOOL MirrorNativeGridLayout(UIView *cell) {
    if (!NSThread.isMainThread) return NO;
    NSString *marker=cell.accessibilityIdentifier;
    NSString *videoID=marker ? MirrorGridItemIDs[marker] : nil;
    YTMirrorNativeRow *row=objc_getAssociatedObject(cell,&MirrorGridCellKey);
    if (!videoID || !IsVideoRemembered(videoID) || !MirrorGridActionInstalled || !MirrorGridSettings) {
        if (MirrorGridDeleting && row.deleting && [row.marker isEqual:marker] && row.grid.superview)
            return YES; // native list is still in its own synchronous removal
        MirrorNativeGridReset(cell); return NO;
    }
    NSDictionary *record=MirrorRecords()[videoID] ?: @{};
    NSString *token=record[@"token"];
    if (row && (![row.marker isEqual:marker] || ![row.videoID isEqual:videoID] ||
        row.settings!=MirrorGridSettings || (row.token ? ![row.token isEqual:token] : token!=nil))) {
        MirrorNativeGridReset(cell); row=nil;
    }
    UIView *title=Get(cell,@"titleLabel");
    UIView *thumbnail=Get(cell,@"thumbnailImageView");
    UIView *author=Get(cell,@"titleDescriptionLabel");
    UIView *container=[title isKindOfClass:UIView.class] ? title.superview : nil;
    if (![title isKindOfClass:UIView.class] || ![thumbnail isKindOfClass:UIView.class] ||
        !container || thumbnail.superview!=container || CGRectGetWidth(container.bounds)<240 ||
        CGRectGetHeight(container.bounds)<100) {
        MirrorNativeGridReset(cell); return NO;
    }
    if (row && (row.grid.superview!=container || Get(row.grid,@"entry")!=row.entry)) { MirrorNativeGridReset(cell); row=nil; }
    if (!row) {
        UIView *candidateGrid=nil;
        @try {
            Class cls=NSClassFromString(@"YTGridVideoView");
            if (!cls || ![cls isSubclassOfClass:UIView.class]) return NO;
            NSMutableDictionary *fields=[record mutableCopy];
            if (![fields[@"title"] isKindOfClass:NSString.class] || ![fields[@"title"] length])
                fields[@"title"]=@"视频信息未记录";
            id entry=MirrorCreateVideoRenderer(fields,videoID);
            if (!entry || !MirrorAppendClearAction(entry,nil)) {
                return NO;
            }
            UIView *grid=[[cls alloc] initWithFrame:container.bounds];
            candidateGrid=grid;
            SEL setEntry=NSSelectorFromString(@"setEntry:");
            if (!grid || !MirrorMethodSignature(grid,setEntry,3,'v')) return NO;
            objc_setAssociatedObject(grid,&MirrorGridOwnedKey,@YES,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            grid.userInteractionEnabled=NO;
            // Mount the native grid before binding its renderer.
            [container addSubview:grid];
            ((void (*)(id,SEL,id))objc_msgSend)(grid,setEntry,entry);
            [grid setNeedsLayout]; [grid layoutIfNeeded];
            UIView *slide=MirrorFindNamedView(grid,@"YTSlideForActionsView",0);
            id button=Get(grid,@"swipeToRevealButton");
            if (Get(grid,@"entry")!=entry || !Yes(slide,@"actionsEnabledRight") ||
                ![button isKindOfClass:UIControl.class]) {
                [grid removeFromSuperview]; return NO;
            }
            MirrorGridConfigureVerticalExit(slide);
            // The native button must target its own grid, not some other host object.
            UIControl *control=button; control.accessibilityLabel=@"清除镜像记忆";
            row=[YTMirrorNativeRow new];
            row.cell=cell; row.settings=MirrorGridSettings; row.grid=grid; row.entry=entry;
            row.marker=marker; row.videoID=videoID; row.token=token;
            row.hiddenViews=[NSMapTable weakToStrongObjectsMapTable];
            MirrorNativeRestoreTitle(cell); MirrorNativeRestoreStyle(cell); MirrorNativeResetCover(cell);
            objc_setAssociatedObject(cell,&MirrorGridCellKey,row,OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            grid.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
            grid.userInteractionEnabled=YES;
            [MirrorGridVisibleCells addObject:cell];
            [MirrorNativeCoverCells addObject:cell];
        } @catch (NSException *error) {
            MirrorNativeGridReset(cell); [candidateGrid removeFromSuperview]; return NO;
        }
    }
    // Hide only the three old settings-row content views, and restore their
    // original visibility at reuse. The surrounding collection is unchanged.
    for (UIView *view in @[title,thumbnail,author ?: title]) {
        if (![view isKindOfClass:UIView.class] || view.superview!=container) continue;
        if (![row.hiddenViews objectForKey:view]) [row.hiddenViews setObject:@(view.hidden) forKey:view];
        view.hidden=YES;
    }
    if (!MirrorSelectionEnabled(row.settings) && !CGRectEqualToRect(row.grid.frame,container.bounds)) row.grid.frame=container.bounds;
    [container bringSubviewToFront:row.grid];
    [row.grid layoutIfNeeded];
    MirrorGridNormalizeFeedback(row);
    UIView *thumb=MirrorFindNamedView(row.grid,@"YTVideoThumbnailView",0);
    if (thumb) { thumb.layer.cornerRadius=8.0; thumb.clipsToBounds=YES; }
    MirrorGridPoster(row,record);
    MirrorSelectionRow(row);
    return YES;
}
