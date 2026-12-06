package com.dpsmpx.craftyvehicles.nativepreview;

public final class WifiDirectLinkTest {
    private static void check(boolean yes){if(!yes)throw new AssertionError();}
    public static void main(String[] args){
        check(WifiDirectLink.canJoin(true,false,"192.168.49.1"));
        check(WifiDirectLink.canJoin(true,false,"10.21.0.8"));
        check(!WifiDirectLink.canJoin(true,true,"192.168.49.1"));
        check(!WifiDirectLink.canJoin(false,false,"192.168.49.1"));
        for(String ip:new String[]{null,"","127.0.0.1","169.254.1.1","::1","0.0.0.0","224.0.0.1","192.168.49.300"})
            check(WifiDirectLink.ownerAddress(ip).isEmpty());
        check(WifiDirectLink.validPeer("02:12:ab:34:56:78"));
        for(String address:new String[]{null,"","00:00:00:00:00:00","FF:FF:FF:FF:FF:FF","00:00:00:00:00","xx:12:ab:34:56:78"})
            check(!WifiDirectLink.validPeer(address));
        check(WifiDirectLink.peerName(null).isEmpty());
        check(WifiDirectLink.peerName("  Device\n\u202eA  ").equals("DeviceA"));
        check(WifiDirectLink.peerName(new String(new char[80]).replace('\0','a')).length()==48);
        System.out.println("WifiDirectLinkTest OK");
    }
}
