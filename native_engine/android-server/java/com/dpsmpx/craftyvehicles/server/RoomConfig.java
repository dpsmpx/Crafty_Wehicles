package com.dpsmpx.craftyvehicles.server;

// Pure Java validation shared by Activity and Service; no Android dependency.
final class RoomConfig {
    final int port,capacity,grace,mode;
    final boolean lan,discover,custom;
    static boolean validInvite(String key){return key==null||key.isEmpty()||key.matches("[0-9a-fA-F]{64}");}
    static int matchCapacity(int mode){return mode==3||mode==6||mode==9||mode==10?4:2;}
    RoomConfig(int port,int capacity,int grace,int mode,boolean lan,boolean discover,boolean custom){
        if(port<1024||port>65535||capacity<1||capacity>8||grace<0||grace>30||mode<0||mode>10||custom&&mode>=2)
            throw new IllegalArgumentException("Invalid room settings");
        this.port=port;this.capacity=mode>=2?matchCapacity(mode):capacity;
        this.grace=grace;this.mode=mode;this.lan=lan;this.discover=lan&&discover;this.custom=custom;
    }
}
