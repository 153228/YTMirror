// Adjust only plugin-owned native settings row geometry. The native collection,
// labels, image view, touch feedback and navigation still belong to the host.
#include <string.h>
#include <math.h>
static char NativeMemoryTitleStyleKey;
static CGFloat MirrorNativeGridPreferredHeight(id item, CGFloat width);

static BOOL MirrorNativeOwnEntry(id entry) {
    id marker = Get(entry, @"accessibilityIdentifier");
    return [marker isKindOfClass:NSString.class] &&
        [marker hasPrefix:@"YTMirror.NativeMemory."] && ![marker hasSuffix:@".Empty"];
}

static CGFloat MirrorNativeLargeWidth(CGFloat rowWidth) {
    return MIN(152.0, MAX(40.0, floor(rowWidth * 0.39)));
}

static BOOL MirrorNativeInstallRowSize(void) {
    static BOOL installed;
    if (installed) return YES;
    Class cls = NSClassFromString(@"YTSettingsSectionController");
    SEL selector = NSSelectorFromString(@"sizeForItemAtIndex:withSize:");
    Method method = cls ? class_getInstanceMethod(cls, selector) : NULL;
    if (!method || method_getNumberOfArguments(method) != 4) return NO;
    char type[128];
    method_getReturnType(method, type, sizeof(type));
    if (strcmp(type, @encode(CGSize)) != 0) return NO;
    method_getArgumentType(method, 2, type, sizeof(type));
    if (strcmp(type, @encode(NSInteger)) != 0) return NO;
    method_getArgumentType(method, 3, type, sizeof(type));
    if (strcmp(type, @encode(CGSize)) != 0) return NO;
    IMP original = method_getImplementation(method);
    IMP hook = imp_implementationWithBlock(^CGSize(id section, NSInteger index, CGSize available) {
        CGSize result = ((CGSize (*)(id, SEL, NSInteger, CGSize))original)(section, selector, index, available);
        NSArray *items = Get(section, @"items");
        if (![items isKindOfClass:NSArray.class] || index < 0 || (NSUInteger)index >= items.count ||
            !MirrorNativeOwnEntry(items[index])) return result;
        CGFloat width = result.width > 0 ? result.width : available.width;
        result.height = MAX(result.height, MAX(106.0, ceil(MirrorNativeLargeWidth(width) * 9.0 / 16.0 + 16.0)));
        CGFloat preferred=MirrorNativeGridPreferredHeight(items[index],width);
        if (preferred>0) result.height=MAX(result.height,ceil(preferred));
        return result;
    });
    InstallHook(cls, selector, method, hook);
    installed = YES;
    return YES;
}

static void MirrorNativeRestoreTitle(UIView *cell) {
    NSDictionary *saved = objc_getAssociatedObject(cell, &NativeMemoryTitleStyleKey);
    if (!saved) return;
    objc_setAssociatedObject(cell, &NativeMemoryTitleStyleKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
    UILabel *label = saved[@"label"];
    label.numberOfLines = [saved[@"lines"] integerValue];
    label.lineBreakMode = [saved[@"break"] integerValue];
}

static void MirrorNativeLargeLayout(UIView *cell) {
    if (![cell.accessibilityIdentifier hasPrefix:@"YTMirror.NativeMemory."] ||
        [cell.accessibilityIdentifier hasSuffix:@".Empty"]) {
        MirrorNativeRestoreTitle(cell);
        return;
    }
    UIView *image = Get(cell, @"thumbnailImageView");
    UIView *title = Get(cell, @"titleLabel");
    UIView *author = Get(cell, @"titleDescriptionLabel");
    if (![image isKindOfClass:UIView.class] || ![title isKindOfClass:UIView.class] ||
        !image.superview || title.superview != image.superview) return;
    if (author && (![author isKindOfClass:UIView.class] || author.superview != image.superview)) return;
    if (cell.effectiveUserInterfaceLayoutDirection == UIUserInterfaceLayoutDirectionRightToLeft) return;
    CGFloat rowWidth = CGRectGetWidth(image.superview.bounds);
    CGFloat width = MirrorNativeLargeWidth(rowWidth);
    CGFloat height = width * 9.0 / 16.0;
    CGFloat rowHeight = CGRectGetHeight(image.superview.bounds);
    // If a host version ignores the sizing hook, leave the original geometry intact.
    if (rowHeight < height + 15.0 || rowWidth < 240.0) return;
    CGFloat left = CGRectGetMinX(image.frame);
    CGFloat top = 8.0;
    CGFloat textX = left + width + 12.0;
    CGFloat textWidth = rowWidth - textX - 16.0;
    if (textWidth < 80.0) return;
    CGFloat authorH = author && !author.hidden ? CGRectGetHeight(author.frame) : 0.0;
    CGFloat titleH = CGRectGetHeight(title.frame);
    if ([title isKindOfClass:UILabel.class]) {
        UILabel *label = (UILabel *)title;
        NSDictionary *saved = objc_getAssociatedObject(cell, &NativeMemoryTitleStyleKey);
        if (saved && saved[@"label"] != label) { MirrorNativeRestoreTitle(cell); saved = nil; }
        if (!saved) {
            objc_setAssociatedObject(cell, &NativeMemoryTitleStyleKey,
                @{@"label":label, @"lines":@(label.numberOfLines), @"break":@(label.lineBreakMode)},
                OBJC_ASSOCIATION_RETAIN_NONATOMIC);
            label.numberOfLines = 4;
            label.lineBreakMode = NSLineBreakByTruncatingTail;
        }
        CGFloat cap = MAX(titleH, rowHeight - 16.0 - authorH - 4.0);
        titleH = MIN(cap, ceil([label sizeThatFits:CGSizeMake(textWidth, cap)].height));
    }
    image.frame = CGRectMake(left, top, width, height);
    title.frame = CGRectMake(textX, top, textWidth, titleH);
    if (author) author.frame = CGRectMake(textX, top + titleH + 4.0, textWidth, authorH);
}
