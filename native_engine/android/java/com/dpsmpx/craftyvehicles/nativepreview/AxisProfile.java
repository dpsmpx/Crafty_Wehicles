package com.dpsmpx.craftyvehicles.nativepreview;

// No Android dependencies: range handling and axis selection are host-testable.
final class AxisProfile {
    static final int AUTO=0,Z_RZ=1,RX_RY=2;
    static int sanitize(int profile){return profile>=AUTO&&profile<=RX_RY?profile:AUTO;}
    static int select(int profile,boolean zPair,boolean rxPair){
        switch(sanitize(profile)){
            case Z_RZ:return zPair?Z_RZ:0;
            case RX_RY:return rxPair?RX_RY:0;
            default:return zPair?Z_RZ:rxPair?RX_RY:0;
        }
    }
    private static boolean finite(float f){return !Float.isNaN(f)&&!Float.isInfinite(f);}
    static boolean centered(float min,float max){return finite(min)&&finite(max)&&min<0&&max>0;}
    static float normalize(float value,float min,float max,float flat,boolean pedal,boolean signedPedal){
        if(!finite(value)||!finite(min)||!finite(max)||!finite(flat)||max<=min)return 0;
        flat=Math.max(0,flat);
        if(pedal){
            // Signed trigger layouts are opt-in: some drivers advertise
            // negative limits yet report zero at rest.
            float rest=signedPedal?min:Math.max(0,min);
            if(max<=rest||value<=rest+flat)return 0;
            return Math.max(0,Math.min(1,(value-rest)/(max-rest)));
        }
        if(!centered(min,max)||Math.abs(value)<=flat)return 0;
        return Math.max(-1,Math.min(1,value/(value>=0?max:-min)));
    }
    static float invert(float value,boolean inverse){return inverse?-value:value;}
}
