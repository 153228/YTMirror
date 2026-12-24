// Native YouTube settings entry and memory list.
static const NSUInteger MirrorSettingsCategory = 0x594d6972;
static const NSUInteger MirrorSettingsGroup = 0x594d6772;

static BOOL MirrorMethodSignature(id target, SEL selector, NSUInteger arguments, char returnType) {
    NSMethodSignature *signature = [target methodSignatureForSelector:selector];
    return signature && signature.numberOfArguments == arguments && signature.methodReturnType[0] == returnType;
}

static BOOL MirrorHookSignature(Method method, unsigned arguments, char returnType) {
    if (!method || method_getNumberOfArguments(method) != arguments) return NO;
    char type[16];
    method_getReturnType(method, type, sizeof(type));
    return type[0] == returnType;
}

static BOOL MirrorIntegerArgument(Method method, unsigned index) {
    char type[16];
    method_getArgumentType(method, index, type, sizeof(type));
    return type[0] == 'Q' || type[0] == 'q' || type[0] == 'I' || type[0] == 'i';
}

#include "NativeMemoryItems.inc"
#include "NativeMemoryIcons.inc"
#include "NativeMemorySearch.inc"
#include "NativeMemorySelection.inc"


static id MirrorNativeIcon(void) {
    id icon = [NSClassFromString(@"YTIIcon") new];
    SEL setType = NSSelectorFromString(@"setIconType:");
    if (MirrorMethodSignature(icon, setType, 3, 'v'))
        ((void (*)(id, SEL, NSInteger))objc_msgSend)(icon, setType, 44);
    return icon;
}

static void MirrorApplyNativeSettingsItems(id settings, NSArray *items, NSUInteger category) {
    SEL modern = NSSelectorFromString(@"setSectionItems:forCategory:title:icon:titleDescription:headerHidden:");
    SEL legacy = NSSelectorFromString(@"setSectionItems:forCategory:title:titleDescription:headerHidden:");
    if (MirrorMethodSignature(settings, modern, 8, 'v')) {
        ((void (*)(id, SEL, id, NSUInteger, id, id, id, BOOL))objc_msgSend)(
            settings, modern, items, category, @"Mirror Memory", MirrorNativeIcon(), nil, NO);
    } else if (MirrorMethodSignature(settings, legacy, 7, 'v')) {
        ((void (*)(id, SEL, id, NSUInteger, id, id, BOOL))objc_msgSend)(
            settings, legacy, items, category, @"Mirror Memory", nil, NO);
    }
}

static BOOL MirrorNativeItemsComplete(NSArray *items) {
    NSUInteger expected = MAX((NSUInteger)1, RememberedVideos().count);
    return items.count == expected;
}

static void MirrorReloadNativeMemory(id settings) {
    if (![settings isKindOfClass:UIViewController.class]) return;
    NSArray *items = MirrorNativeItems(settings);
    if (!MirrorNativeItemsComplete(items)) return;
    MirrorApplyNativeSettingsItems(settings, items, MirrorSettingsCategory);
    SEL reload = NSSelectorFromString(@"reloadData");
    if (MirrorMethodSignature(settings, reload, 2, 'v'))
        ((void (*)(id, SEL))objc_msgSend)(settings, reload);
}

static void MirrorUpdateSettings(id manager, NSUInteger category) {
    id settings = nil;
    @try { settings = [manager valueForKey:@"_settingsViewControllerDelegate"]; }
    @catch (__unused NSException *error) { return; }
    if (![settings isKindOfClass:UIViewController.class]) return;
    NSArray *items = MirrorNativeItems(settings);
    if (!MirrorNativeItemsComplete(items)) return;
    MirrorApplyNativeSettingsItems(settings, items, category);
}

static BOOL InstallMirrorSettings(void) {
    BOOL coverReady=MirrorInstallNativeCover();
    BOOL gridReady=MirrorInstallGridAction();
    BOOL searchReady=MirrorInstallMemorySearch();
    static BOOL categoryInstalled, updateInstalled, groupsInstalled, titleInstalled, groupCategoriesInstalled;
    Class presentation = object_getClass(NSClassFromString(@"YTAppSettingsPresentationData"));
    SEL categorySelector = NSSelectorFromString(@"settingsCategoryOrder");
    Method method = presentation ? class_getInstanceMethod(presentation, categorySelector) : NULL;
    if (!categoryInstalled && MirrorHookSignature(method, 2, '@')) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^id(id receiver) {
            NSArray *order = ((id (*)(id, SEL))original)(receiver, categorySelector);
            if (![order isKindOfClass:NSArray.class] || [order containsObject:@(MirrorSettingsCategory)]) return order;
            NSMutableArray *result = order.mutableCopy;
            NSUInteger index = [result indexOfObject:@1];
            [result insertObject:@(MirrorSettingsCategory) atIndex:index == NSNotFound ? result.count : index + 1];
            return result;
        });
        InstallHook(presentation, categorySelector, method, hook);
        categoryInstalled = YES;
    }
    Class manager = NSClassFromString(@"YTSettingsSectionItemManager");
    SEL update = NSSelectorFromString(@"updateSectionForCategory:withEntry:");
    method = manager ? class_getInstanceMethod(manager, update) : NULL;
    if (!updateInstalled && MirrorHookSignature(method, 4, 'v') &&
        MirrorIntegerArgument(method, 2) && IsObjectArgument(method, 3)) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^(id receiver, NSUInteger category, id entry) {
            if (category == MirrorSettingsCategory) MirrorUpdateSettings(receiver, category);
            else ((void (*)(id, SEL, NSUInteger, id))original)(receiver, update, category, entry);
        });
        InstallHook(manager, update, method, hook);
        updateInstalled = YES;
    }
    Class groupClass = NSClassFromString(@"YTSettingsGroupData");
    SEL groupTitle = NSSelectorFromString(@"titleForSettingGroupType:");
    method = groupClass ? class_getInstanceMethod(groupClass, groupTitle) : NULL;
    if (!titleInstalled && MirrorHookSignature(method, 3, '@') && MirrorIntegerArgument(method, 2)) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^id(id receiver, NSUInteger type) {
            return type == MirrorSettingsGroup ? @"YTMirror" :
                ((id (*)(id, SEL, NSUInteger))original)(receiver, groupTitle, type);
        });
        InstallHook(groupClass, groupTitle, method, hook);
        titleInstalled = YES;
    }
    SEL groupCategories = NSSelectorFromString(@"orderedCategoriesForGroupType:");
    method = groupClass ? class_getInstanceMethod(groupClass, groupCategories) : NULL;
    if (!groupCategoriesInstalled && MirrorHookSignature(method, 3, '@') && MirrorIntegerArgument(method, 2)) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^id(id receiver, NSUInteger type) {
            return type == MirrorSettingsGroup ? @[@(MirrorSettingsCategory)] :
                ((id (*)(id, SEL, NSUInteger))original)(receiver, groupCategories, type);
        });
        InstallHook(groupClass, groupCategories, method, hook);
        groupCategoriesInstalled = YES;
    }
    Class groupPresentation = object_getClass(NSClassFromString(@"YTAppSettingsGroupPresentationData"));
    SEL groups = NSSelectorFromString(@"orderedGroups");
    method = groupPresentation ? class_getInstanceMethod(groupPresentation, groups) : NULL;
    if (!groupsInstalled && titleInstalled && groupCategoriesInstalled &&
        MirrorHookSignature(method, 2, '@')) {
        IMP original = method_getImplementation(method);
        IMP hook = imp_implementationWithBlock(^id(id receiver) {
            NSArray *current = ((id (*)(id, SEL))original)(receiver, groups);
            if (![current isKindOfClass:NSArray.class]) return current;
            SEL initializer = NSSelectorFromString(@"initWithGroupType:");
            id group = [groupClass alloc];
            if (!MirrorMethodSignature(group, initializer, 3, '@')) return current;
            group = ((id (*)(id, SEL, NSUInteger))objc_msgSend)(group, initializer, MirrorSettingsGroup);
            if (!group) return current;
            NSMutableArray *result = current.mutableCopy;
            [result insertObject:group atIndex:0];
            return result;
        });
        InstallHook(groupPresentation, groups, method, hook);
        groupsInstalled = YES;
    }
    BOOL ready=coverReady && gridReady && searchReady && categoryInstalled && updateInstalled &&
        groupsInstalled && titleInstalled && groupCategoriesInstalled;
    return ready;
}
