package com.dpsmpx.craftyvehicles.nativepreview;

final class ReplayStatus {
    final String state;final long serial,duration,bytes,missed;final int count;final boolean automatic;
    private ReplayStatus(String state,long serial,int count,long duration,long bytes,long missed,boolean automatic){
        this.state=state;this.serial=serial;this.count=count;this.duration=duration;this.bytes=bytes;this.missed=missed;this.automatic=automatic;
    }
    boolean active(){return state.equals("REC");}
    boolean pending(){return state.equals("READY")||state.equals("LIMIT")||state.equals("INVALID");}
    static ReplayStatus parse(String raw){
        if(raw==null||raw.length()>160)return null;
        String[] f=raw.split("\t",-1);
        if(f.length!=8||!f[0].equals("REPLAY1")||!f[1].matches("IDLE|REC|READY|LIMIT|INVALID")||!f[7].matches("0|1"))return null;
        try{
            long serial=Long.parseLong(f[2]),duration=Long.parseLong(f[4]),bytes=Long.parseLong(f[5]),missed=Long.parseLong(f[6]);
            int count=Integer.parseInt(f[3]);
            if(serial<0||duration<0||duration>1800000000L||bytes<12||bytes>32L*1024*1024||missed<0||missed>36000||count<0||count>36001)return null;
            ReplayStatus s=new ReplayStatus(f[1],serial,count,duration,bytes,missed,f[7].equals("1"));
            if((s.active()||s.pending())&&serial==0||s.pending()&&count==0||s.state.equals("IDLE")&&count!=0)return null;
            return s;
        }catch(NumberFormatException e){return null;}
    }
    static String clock(long us){long seconds=Math.max(0,us)/1000000;return seconds/60+":"+(seconds%60<10?"0":"")+seconds%60;}
}
