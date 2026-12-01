package com.dpsmpx.craftyvehicles.nativepreview;

// Pure geometry for tests. Conservatively clear the radius of every
// reported rounded corner, plus an extra density-scaled margin.
final class HudInsets {
    final int left,top,right,bottom;
    HudInsets(int l,int t,int r,int b){left=l;top=t;right=r;bottom=b;}
    HudInsets merge(HudInsets o){
        return new HudInsets(Math.max(left,o.left),Math.max(top,o.top),Math.max(right,o.right),Math.max(bottom,o.bottom));
    }
    static HudInsets corners(int tl,int tr,int br,int bl){
        return new HudInsets(Math.max(tl,bl),Math.max(tl,tr),Math.max(tr,br),Math.max(bl,br));
    }
    HudInsets padded(int p){return new HudInsets(left+p,top+p,right+p,bottom+p);}
}
