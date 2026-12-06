package com.dpsmpx.craftyvehicles.nativepreview;

/** Pure validation for untrusted, transient OS discovery data. */
final class WifiDirectLink {
    static String ownerAddress(String ip){
        return RoomDirectory.validAddress(ip)&&!ip.startsWith("127.")&&!ip.startsWith("169.254.")?ip:"";
    }
    static boolean canJoin(boolean group,boolean owner,String ip){
        return group&&!owner&&!ownerAddress(ip).isEmpty();
    }
    static boolean validPeer(String address){
        return address!=null&&address.matches("(?i)[0-9a-f]{2}(:[0-9a-f]{2}){5}")
            &&!address.equals("00:00:00:00:00:00")&&!address.equalsIgnoreCase("ff:ff:ff:ff:ff:ff");
    }
    static String peerName(String name){
        String safe=name==null?"":name.replaceAll("[\\p{Cntrl}\\p{Cf}]","").trim();
        return safe.length()>48?safe.substring(0,48):safe;
    }
}
