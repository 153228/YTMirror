// Scoped runtime lookups used by the memory list.
static UIView *MirrorFindNamedView(UIView *root, NSString *name, NSUInteger depth) {
    if (!root || depth > 12) return nil;
    if ([root isKindOfClass:NSClassFromString(name)]) return root;
    for (UIView *child in root.subviews) {
        UIView *found = MirrorFindNamedView(child, name, depth+1);
        if (found) return found;
    }
    return nil;
}


static UICollectionView *MirrorFindCollectionView(UIView *cell) {
    for (UIView *v=cell; v; v=v.superview)
        if ([v isKindOfClass:UICollectionView.class]) return (UICollectionView *)v;
    return nil;
}


static id MirrorReadObjectIvar(id object, const char *name) {
    Ivar var=object?class_getInstanceVariable([object class],name):NULL;
    if (!var || ivar_getTypeEncoding(var)[0]!='@') return nil;
    return object_getIvar(object,var);
}
