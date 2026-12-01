package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashSet;
import java.util.ArrayList;

// UI-thread ownership, one atomic published bitmask for the GL thread.
// Different pointer IDs on the same button are independent.
final class ControlState {
    static final int LEFT=1, RIGHT=2, DRIVE=4, REVERSE=8, BRAKE=16;
    private final ArrayList<HashSet<Integer>> fingers=new ArrayList<>();
    private volatile int mask;
    ControlState(){for(int i=0;i<5;i++)fingers.add(new HashSet<Integer>());}
    private HashSet<Integer> set(int bit){return fingers.get(Integer.numberOfTrailingZeros(bit));}
    private void publish(){
        int next=0;for(int i=0;i<5;i++)if(!fingers.get(i).isEmpty())next|=1<<i;
        mask=next;
    }
    void down(int bit,int id){set(bit).add(id);publish();}
    void up(int bit,int id){set(bit).remove(id);publish();}
    void cancel(int bit){set(bit).clear();publish();}
    void clear(){for(HashSet<Integer> f:fingers)f.clear();publish();}
    int snapshot(){return mask;}
    static boolean held(int mask,int bit){return (mask&bit)!=0;}
    static float throttle(int mask){return (held(mask,DRIVE)?1:0)-(held(mask,REVERSE)?1:0);}
    // Vehicle forward is +Z, therefore its local right is -X.
    static float steer(int mask){return (held(mask,LEFT)?1:0)-(held(mask,RIGHT)?1:0);}
}
