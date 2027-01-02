package com.dpsmpx.craftyvehicles.nativepreview;

// Preferences and fit policy are independent of Android widgets.
final class TouchLayout {
    static final int DEFAULT_SIZE=100,DEFAULT_OPACITY=85;
    static final int DUAL=0,SWIPE=1,BUTTONS=2,DEFAULT_DEADZONE=12;
    final int scheme,deadzone,sensitivity;
    final int size,opacity,steerInset,pedalInset,steerRaise,pedalRaise;
    final boolean mirrored,preciseDrive,brakeOnRelease;
    TouchLayout(int size,int opacity,boolean mirrored){this(size,opacity,mirrored,0,0,0,0);}
    TouchLayout(int size,int opacity,boolean mirrored,int steerInset,int pedalInset,int steerRaise,int pedalRaise){
        this(size,opacity,mirrored,steerInset,pedalInset,steerRaise,pedalRaise,DUAL,DEFAULT_DEADZONE,100,false,false);
    }
    private TouchLayout(int size,int opacity,boolean mirrored,int steerInset,int pedalInset,int steerRaise,int pedalRaise,int scheme,int deadzone,int sensitivity,boolean preciseDrive,boolean brakeOnRelease){
        this.preciseDrive=preciseDrive;this.brakeOnRelease=brakeOnRelease;
        this.scheme=scheme>=DUAL&&scheme<=BUTTONS?scheme:DUAL;
        this.deadzone=Math.max(0,Math.min(40,deadzone));
        this.sensitivity=Math.max(25,Math.min(200,sensitivity));
        this.size=Math.max(85,Math.min(150,size));
        this.opacity=Math.max(35,Math.min(100,opacity));
        this.mirrored=mirrored;this.steerInset=percent(steerInset);this.pedalInset=percent(pedalInset);this.steerRaise=percent(steerRaise);this.pedalRaise=percent(pedalRaise);
    }
    private static int percent(int n){return Math.max(0,Math.min(100,n));}
    TouchLayout withStyle(int size,int opacity,boolean mirrored){return new TouchLayout(size,opacity,mirrored,steerInset,pedalInset,steerRaise,pedalRaise,scheme,deadzone,sensitivity,preciseDrive,brakeOnRelease);}
    TouchLayout withPosition(boolean steering,int inset,int raise){
        return new TouchLayout(size,opacity,mirrored,steering?inset:steerInset,steering?pedalInset:inset,steering?raise:steerRaise,steering?pedalRaise:raise,scheme,deadzone,sensitivity,preciseDrive,brakeOnRelease);
    }
    TouchLayout withInput(int scheme,int deadzone,int sensitivity){
        return new TouchLayout(size,opacity,mirrored,steerInset,pedalInset,steerRaise,pedalRaise,scheme,deadzone,sensitivity,preciseDrive,brakeOnRelease);
    }
    TouchLayout withDrive(boolean precise,boolean brake){
        return new TouchLayout(size,opacity,mirrored,steerInset,pedalInset,steerRaise,pedalRaise,scheme,deadzone,sensitivity,precise,brake);
    }
    boolean same(TouchLayout other){
        return preciseDrive==other.preciseDrive&&brakeOnRelease==other.brakeOnRelease
            &&scheme==other.scheme&&deadzone==other.deadzone&&sensitivity==other.sensitivity
            &&size==other.size&&opacity==other.opacity&&mirrored==other.mirrored&&steerInset==other.steerInset&&pedalInset==other.pedalInset&&steerRaise==other.steerRaise&&pedalRaise==other.pedalRaise;
    }
    static final class Geometry {
        final int width,height,steerX,pedalX,steerY,pedalY,totalHeight,travel,raise,steerWidth,pedalWidth;
        final boolean stacked;
        Geometry(int width,int height,int steerX,int pedalX,int steerY,int pedalY,int totalHeight,int travel,int raise,int steerWidth,int pedalWidth,boolean stacked){
            this.width=width;this.height=height;this.steerX=steerX;this.pedalX=pedalX;this.steerY=steerY;this.pedalY=pedalY;
            this.totalHeight=totalHeight;this.travel=travel;this.raise=raise;this.steerWidth=steerWidth;this.pedalWidth=pedalWidth;this.stacked=stacked;
        }
    }
    Geometry geometry(int available,int base,int baseHeight,int min,int gap,int raiseLimit){
        available=Math.max(1,available);gap=Math.max(0,Math.min(gap,Math.max(0,(available/3-1)/2)));
        boolean stacked=available<5*(min+2*gap);
        int width=Math.max(1,Math.min(Math.max(min,preferredWidth(base)),available/(stacked?3:5)-2*gap));
        int height=Math.max(min,preferredWidth(baseHeight)),row=height+2*gap,sw=2*(width+2*gap),pw=3*(width+2*gap);
        if(stacked)return new Geometry(width,height,mirrored?Math.max(0,available-sw):0,mirrored?0:Math.max(0,available-pw),0,row,2*row,0,0,sw,pw,true);
        int travel=Math.max(0,(available-sw-pw)/2),raise=Math.max(0,raiseLimit);
        int sx=travel*steerInset/100,px=travel*pedalInset/100;
        int sy=raise*steerRaise/100,py=raise*pedalRaise/100,top=Math.max(sy,py);
        return new Geometry(width,height,mirrored?available-sw-sx:sx,mirrored?px:available-pw-px,top-sy,top-py,row+top,travel,raise,sw,pw,false);
    }
    static TouchLayout defaults(){return new TouchLayout(DEFAULT_SIZE,DEFAULT_OPACITY,false);}
    int preferredWidth(int base){return Math.max(1,Math.round(base*size/100f));}
    int fitWidth(int available,int base,int gap){
        // Five primary controls. Keep the two banks disjoint even on
        // narrow surfaces; a landscape phone normally has ample width.
        return Math.max(1,Math.min(preferredWidth(base),available/5-2*gap));
    }
    int alpha(){return Math.round(opacity*255/100f);}
}
