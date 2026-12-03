package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.Locale;

// Strict, bounded plain-text v1 invitation. No URL handlers, DNS, auto-connect,
// code execution or storage. Explicit confirmation belongs to the Activity.
final class LanInvitation {
    static final int MAX_LENGTH=128;
    final String address,code;
    final int port;
    private LanInvitation(String address,int port,String code){
        this.address=address;this.port=port;this.code=code;
    }
    static boolean usableAddress(String ip){
        if(ip==null||ip.length()<7||ip.length()>15)return false;
        String[] parts=ip.split("\\.",-1);
        if(parts.length!=4)return false;
        int first=-1;
        for(int i=0;i<4;i++){
            String p=parts[i];
            if(p.isEmpty()||p.length()>3||(p.length()>1&&p.charAt(0)=='0'))return false;
            int n=0;
            for(int j=0;j<p.length();j++){char ch=p.charAt(j);if(ch<'0'||ch>'9')return false;n=n*10+ch-'0';}
            if(n>255)return false;
            if(i==0)first=n;
        }
        // Invitations are for another device, never loopback, unspecified or multicast.
        return first>0&&first!=127&&first<224;
    }
    static LanInvitation create(String address,int port,String code){
        if(!usableAddress(address)||port<1024||port>65535||code==null||(!code.isEmpty()&&!code.matches("[0-9a-fA-F]{64}")))return null;
        return new LanInvitation(address,port,code.toLowerCase(Locale.ROOT));
    }
    static LanInvitation parse(String raw){
        if(raw==null||raw.length()>MAX_LENGTH)return null;
        String[] fields=raw.trim().split("\\|",-1);
        if(fields.length!=4||!fields[0].equals("CVLAN1")||!fields[2].matches("[1-9][0-9]{3,4}"))return null;
        return create(fields[1],Integer.parseInt(fields[2]),fields[3]);
    }
    String encode(){return "CVLAN1|"+address+"|"+port+"|"+code;}
    String endpoint(){return address+":"+port;}
    boolean protectedRoom(){return !code.isEmpty();}
}
