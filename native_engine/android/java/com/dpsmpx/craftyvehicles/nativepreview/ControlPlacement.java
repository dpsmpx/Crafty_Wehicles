package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

// Same geometry for default positions, dragging and saved normalized coordinates.
final class ControlPlacement {
    static int clamp(int n,int lo,int hi){return Math.max(lo,Math.min(hi,n));}
    static final class Box {
        final int x,y,side;
        Box(int x,int y,int side){this.x=x;this.y=y;this.side=side;}
        boolean overlaps(Box b){return x<b.x+b.side&&x+side>b.x&&y<b.y+b.side&&y+side>b.y;}
    }
    static final class Position {
        static final int DEFAULT_SCALE=100;
        final int x,y,scale;
        Position(int x,int y){this(x,y,DEFAULT_SCALE);}
        Position(int x,int y,int scale){this.x=clamp(x,0,10000);this.y=clamp(y,0,10000);this.scale=clamp(scale,75,150);}
        Position withScale(int value){return new Position(x,y,value);}
        int side(int base,int min,int max){return clamp(Math.round(base*scale/100f),min,max);}
        static Position from(int x,int y,int w,int h,int side,boolean mirror){
            int dx=Math.max(1,w-side),dy=Math.max(1,h-side);
            int px=clamp((int)Math.round(10000.0*x/dx),0,10000);
            return new Position(mirror?10000-px:px,(int)Math.round(10000.0*y/dy));
        }
        static Position parse(String s){
            if(s==null||s.length()>24)return null;
            String[] p=s.split(":",-1);if(p.length!=2&&p.length!=3)return null;
            try{int x=Integer.parseInt(p[0]),y=Integer.parseInt(p[1]),scale=p.length==3?Integer.parseInt(p[2]):DEFAULT_SCALE;return x<0||x>10000||y<0||y>10000||scale<75||scale>150?null:new Position(x,y,scale);}catch(NumberFormatException e){return null;}
        }
        String encode(){return x+":"+y+":"+scale;}
        Box box(int w,int h,int side,boolean mirror){
            return new Box((int)Math.round((long)Math.max(0,w-side)*(mirror?10000-x:x)/10000.0),(int)Math.round((long)Math.max(0,h-side)*y/10000.0),side);
        }
    }
    static List<Box> slots(int w,int h,int side,int gap,boolean mirror){
        ArrayList<Box> out=new ArrayList<>();
        if(w<side||h<side||side<=0)return out;
        int pitch=side+Math.max(0,gap),cols=(w+gap)/pitch,rows=(h+gap)/pitch;
        // First five: steering at left, pedals at right. Then alternate edge columns
        // upward, leaving the central columns empty on normal landscape displays.
        HashSet<String> seen=new HashSet<>();
        for(int c:new int[]{0,1,cols-3,cols-2,cols-1})add(out,seen,c,0,cols,rows,w,h,side,pitch,mirror);
        for(int row=1;row<rows;row++)for(int c:new int[]{cols-1,0,cols-2,1,cols-3})add(out,seen,c,row,cols,rows,w,h,side,pitch,mirror);
        for(int c=0;c<cols;c++)add(out,seen,c,0,cols,rows,w,h,side,pitch,mirror);
        // Last resort: the top edge of the control region, never the interior.
        for(int c=0;c<cols;c++)add(out,seen,c,rows-1,cols,rows,w,h,side,pitch,mirror);
        return out;
    }
    private static void add(List<Box> out,Set<String> seen,int c,int row,int cols,int rows,int w,int h,int side,int pitch,boolean mirror){
        if(c<0||c>=cols||row<0||row>=rows||!seen.add(c+":"+row))return;
        // Spread the two banks all the way to the physical safe edges.
        int x=cols==1?0:(int)((long)(w-side)*c/(cols-1)),y=h-side-row*pitch;
        out.add(new Box(mirror?w-side-x:x,y,side));
    }
    static boolean free(Box b,List<Box> used){for(Box other:used)if(b.overlaps(other))return false;return true;}
    static int baseSide(int w,int h,int preferred,int min,int gap,int primaryCount){
        int max=Math.max(min,preferred);
        for(int side=max;side>=min;side--)if(slots(w,h,side,gap,false).size()>=primaryCount)return side;
        return min;
    }
    static final class Plan {
        final List<Box> boxes;final int height,base,overflow;
        final boolean rail;
        Plan(List<Box> boxes,int height,int base,boolean rail){
            this.boxes=boxes;this.height=height;this.base=base;this.rail=rail;
            int missing=0;for(Box b:boxes)if(b==null)missing++;overflow=missing;
        }
        boolean primaryFits(int count){for(int i=0;i<Math.min(count,boxes.size());i++)if(boxes.get(i)==null)return false;return true;}
    }
    private static Plan planAt(List<Position> positions,int w,int h,int preferred,int min,int max,int gap,boolean mirror,boolean rail){
        int base=baseSide(w,h,preferred,min,gap,Math.min(positions.size(),8));
        ArrayList<Box> used=new ArrayList<>(),boxes=new ArrayList<>();
        Map<Integer,List<Box>> candidates=new HashMap<>();
        for(int i=0;i<positions.size();i++){
            Position saved=positions.get(i);int side=saved==null?base:saved.side(base,min,max);
            List<Box> slots=candidates.get(side);
            if(slots==null){slots=slots(w,h,side,gap,mirror);candidates.put(side,slots);}
            Box b=place(slots,used,i,saved,w,h,side,mirror);
            if(b==null&&side>min){
                slots=candidates.get(min);
                if(slots==null){slots=slots(w,h,min,gap,mirror);candidates.put(min,slots);}
                b=place(slots,used,i,saved,w,h,min,mirror);
            }
            boxes.add(b);if(b!=null)used.add(b);
        }
        return new Plan(boxes,h,base,rail);
    }
    static Plan plan(List<Position> positions,int w,int h,int preferred,int min,int max,int gap,int railHeight,boolean mirror){
        Plan full=planAt(positions,w,h,preferred,min,max,gap,mirror,false);
        // Do not let an oversized saved pedal displace another hold control.
        if(!full.primaryFits(5)){
            ArrayList<Position> safe=new ArrayList<>(positions);
            for(int i=0;i<Math.min(5,safe.size());i++)safe.set(i,null);
            Plan recovery=planAt(safe,w,h,min,min,max,gap,mirror,false);
            if(recovery.primaryFits(5)){positions=safe;preferred=min;full=recovery;}
        }
        // Keep the five hold controls out of the scrollable rail. Never give up
        // a pedal to make space for the optional direct-action overflow.
        if(full.overflow==0||railHeight<=0||h-railHeight<min)return full;
        Plan withRail=planAt(positions,w,h-railHeight,preferred,min,max,gap,mirror,true);
        return withRail.primaryFits(5)?withRail:full;
    }
    // Analog layout order: movement, optional camera, brake, then quick
    // actions (fire first when available). Keep two inner columns free
    // for the brake and first action even on short landscape displays.
    static int stickBase(int base){return Math.round(base*2.4f);}
    static int stickMin(int min){return min+min/2;}
    static int stickMax(int max){return max*2;}
    static Plan sticks(List<Position> positions,boolean dual,int w,int h,int preferred,int min,int max,int gap,int railHeight,boolean mirror){
        int count=dual?2:1,primary=Math.min(count+2,positions.size());
        if(h<stickMin(min)||w<count*(stickMin(min)+gap)+2*min+gap)return null;
        Plan full=sticksAt(positions,count,w,h,preferred,min,max,gap,mirror,false);
        if(!full.primaryFits(primary)){
            // Saved controls may be impossible after a rotation or a dock change.
            ArrayList<Position> safe=new ArrayList<>(positions);
            for(int i=0;i<primary;i++)safe.set(i,null);
            full=sticksAt(safe,count,w,h,min,min,max,gap,mirror,false);
            if(!full.primaryFits(primary))return null;
            positions=safe;
        }
        if(full.overflow==0||railHeight<=0||h-railHeight<2*min)return full;
        Plan rail=sticksAt(positions,count,w,h-railHeight,preferred,min,max,gap,mirror,true);
        return rail.primaryFits(primary)?rail:full;
    }
    private static Plan sticksAt(List<Position> positions,int count,int w,int h,int preferred,int min,int max,int gap,boolean mirror,boolean rail){
        int base=Math.min(preferred,Math.min(h,(w-count*(stickMin(min)+gap)-gap)/2));
        int limit=Math.min(Math.min(stickMax(max),h),(w-2*base-gap)/count-gap);
        ArrayList<Box> boxes=new ArrayList<>(),used=new ArrayList<>();
        for(int i=0;i<count;i++){
            Position saved=positions.get(i);
            int side=(saved==null?new Position(0,0):saved).side(stickBase(base),stickMin(min),limit);
            Box edge=new Box((i==0)==mirror?w-side:0,h-side,side);
            Box b=place(Collections.singletonList(edge),used,0,saved,w,h,side,mirror);
            boxes.add(b);if(b!=null)used.add(b);
        }
        if(used.size()<count){
            while(boxes.size()<positions.size())boxes.add(null);
            return new Plan(boxes,h,base,rail);
        }
        int left=boxes.get(0).side+gap,right=count==2?boxes.get(1).side+gap:0;
        Map<Integer,List<Box>> candidates=new HashMap<>();
        for(int i=count;i<positions.size();i++){
            Position saved=positions.get(i);
            int side=saved==null?base:saved.side(base,min,max);
            Box b=null;
            while(b==null){
                List<Box> slots=candidates.get(side);
                if(slots==null){
                    slots=new ArrayList<>();
                    // Brake beside the thumb, fire beside the camera. Fill
                    // upwards and along outer edges before using more space.
                    int pitch=side+gap;
                    for(int y=h-side;y>=0;y-=pitch){
                        for(int x:y==h-side?new int[]{left,w-side-right,0,w-side}:new int[]{w-side-right,left,w-side,0}){
                            if(x>=0&&x+side<=w)slots.add(new Box(mirror?w-side-x:x,y,side));
                        }
                    }
                    for(Box edge:slots(w,h,side,gap,mirror)){
                        if(edge.x+side<=w*2/5||edge.x>=w*3/5)slots.add(edge);
                    }
                    candidates.put(side,slots);
                }
                b=place(slots,used,i==count?0:1,saved,w,h,side,mirror);
                if(side==min)break;
                side=min;
            }
            boxes.add(b);if(b!=null)used.add(b);
        }
        return new Plan(boxes,h,base,rail);
    }
    static Plan editorPlan(List<Position> positions,int w,int h,int preferred,int min,int max,int gap,boolean mirror){
        // Missing tools remain in the editor toolbar, so no additional rail is reserved.
        return planAt(positions,w,h,preferred,min,max,gap,mirror,false);
    }
    static Box place(List<Box> slots,List<Box> used,int index,Position saved,int w,int h,int side,boolean mirror){
        if(saved!=null&&w>=side&&h>=side){Box b=saved.box(w,h,side,mirror);if(free(b,used))return b;}
        if(index<slots.size()&&free(slots.get(index),used))return slots.get(index);
        for(Box b:slots)if(free(b,used))return b;
        return null;
    }
}
