package com.dpsmpx.craftyvehicles.net;

import java.util.Locale;

// Strict, bounded plain-text v1 invitation. No URL handlers, DNS, auto-connect,
// code execution or storage. Explicit confirmation belongs to the Activity.
public final class LanInvitation {
    public static final int MAX_LENGTH=128;
    public final String address,code;
    public final int port;
    public final boolean sharedEditor;
    private LanInvitation(String address,int port,String code,boolean sharedEditor){
        this.address=address;this.port=port;this.code=code;this.sharedEditor=sharedEditor;
    }
    public static boolean usableAddress(String ip){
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
    public static LanInvitation create(String address,int port,String code){return create(address,port,code,false);}
    public static LanInvitation createShared(String address,int port,String code){return create(address,port,code,true);}
    private static LanInvitation create(String address,int port,String code,boolean sharedEditor){
        if(!usableAddress(address)||port<1024||port>65535||code==null||(!code.isEmpty()&&!code.matches("[0-9a-fA-F]{64}")))return null;
        return new LanInvitation(address,port,code.toLowerCase(Locale.ROOT),sharedEditor);
    }
    // Existing gameplay-only parser remains strict for server-side callers.
    public static LanInvitation parse(String raw){return parseKind(raw,false);}
    public static LanInvitation parseShared(String raw){return parseKind(raw,true);}
    public static LanInvitation parseAny(String raw){
        LanInvitation game=parse(raw);return game!=null?game:parseShared(raw);
    }
    private static LanInvitation parseKind(String raw,boolean sharedEditor){
        if(raw==null||raw.length()>MAX_LENGTH)return null;
        String[] fields=raw.trim().split("\\|",-1);
        if(fields.length!=4||!fields[0].equals(sharedEditor?"CVEDIT1":"CVLAN1")||!fields[2].matches("[1-9][0-9]{3,4}"))return null;
        return create(fields[1],Integer.parseInt(fields[2]),fields[3],sharedEditor);
    }
    // Never use DNS or public IP lookup. Let the user choose the reachable interface.
    public static String[] localAddresses(){
        java.util.TreeSet<String> addresses=new java.util.TreeSet<>();
        try{
            java.util.Enumeration<java.net.NetworkInterface> interfaces=java.net.NetworkInterface.getNetworkInterfaces();
            while(interfaces!=null&&interfaces.hasMoreElements()){
                java.net.NetworkInterface network=interfaces.nextElement();
                if(!network.isUp()||network.isLoopback())continue;
                java.util.Enumeration<java.net.InetAddress> ips=network.getInetAddresses();
                while(ips.hasMoreElements()){
                    java.net.InetAddress ip=ips.nextElement();
                    if(ip instanceof java.net.Inet4Address&&usableAddress(ip.getHostAddress()))addresses.add(ip.getHostAddress());
                }
            }
        }catch(java.net.SocketException|SecurityException e){addresses.clear();}
        return addresses.toArray(new String[0]);
    }
    public String encode(){return (sharedEditor?"CVEDIT1|":"CVLAN1|")+address+"|"+port+"|"+code;}
    public String endpoint(){return address+":"+port;}
    public boolean protectedRoom(){return !code.isEmpty();}
}
