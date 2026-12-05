package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.HashSet;

// Two independent binding banks. 0 means unbound. Stable action indices;
// validated preferences cannot inject arbitrary commands or duplicate keys.
final class KeyBindings {
    static final int LEFT=0,RIGHT=1,FORWARD=2,REVERSE=3,BRAKE=4,FIRE=5,RELOAD=6,UP=7,DOWN=8,EQUIPMENT=9,GROUP=10,ZOOM_IN=11,ZOOM_OUT=12,COUNT=13;
    private final int[] defaults,allowed;
    private int[] keys;
    KeyBindings(int[] defaults,int[] allowed){
        if(defaults.length!=COUNT)throw new IllegalArgumentException("defaults");
        this.defaults=defaults.clone();this.allowed=allowed.clone();
        if(!valid(defaults))throw new IllegalArgumentException("defaults");
        keys=defaults.clone();
    }
    boolean accepts(int code){if(code==0)return true;for(int a:allowed)if(code==a)return true;return false;}
    private boolean valid(int[] candidate){
        if(candidate.length!=COUNT)return false;
        HashSet<Integer> seen=new HashSet<>();
        for(int code:candidate)if(!accepts(code)||(code!=0&&!seen.add(code)))return false;
        return true;
    }
    int get(int action){return keys[action];}
    int action(int code){if(code==0)return -1;for(int i=0;i<COUNT;i++)if(keys[i]==code)return i;return -1;}
    void bind(int action,int code){
        if(action<0||action>=COUNT||!accepts(code))return;
        int other=action(code);
        if(other>=0&&other!=action)keys[other]=keys[action];
        keys[action]=code;
    }
    void reset(){keys=defaults.clone();}
    KeyBindings copy(){KeyBindings result=new KeyBindings(defaults,allowed);result.keys=keys.clone();return result;}
    String save(){
        StringBuilder s=new StringBuilder();for(int i=0;i<COUNT;i++){if(i>0)s.append(',');s.append(keys[i]);}return s.toString();
    }
    boolean load(String saved){
        if(saved==null||saved.length()>256)return false;
        String[] parts=saved.split(",",-1);if(parts.length!=COUNT)return false;
        int[] next=new int[COUNT];
        try{for(int i=0;i<COUNT;i++)next[i]=Integer.parseInt(parts[i]);}catch(NumberFormatException e){return false;}
        if(!valid(next))return false;
        keys=next;return true;
    }
}
