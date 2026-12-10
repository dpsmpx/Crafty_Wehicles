package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class RoomDirectoryTest {
    static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        check(RoomDirectory.validAddress("192.168.1.1")&&RoomDirectory.validAddress("127.0.0.1"),"explicit local IPv4");
        check(!RoomDirectory.validAddress("0.0.0.0")&&!RoomDirectory.validAddress("01.2.3.4")&&!RoomDirectory.validAddress("224.0.0.1")&&!RoomDirectory.validAddress("host.local"),"strict endpoint");
        check("192.168.43.255".equals(RoomDirectory.subnetBroadcast("192.168.43.18",24)),"hotspot broadcast");
        check("10.2.3.127".equals(RoomDirectory.subnetBroadcast("10.2.3.70",26)),"non-octet prefix");
        check("172.31.255.255".equals(RoomDirectory.subnetBroadcast("172.16.4.3",12)),"private network boundary");
        check("169.254.255.255".equals(RoomDirectory.subnetBroadcast("169.254.8.9",16)),"link-local broadcast");
        check(RoomDirectory.subnetBroadcast("8.8.8.8",24)==null&&RoomDirectory.subnetBroadcast("172.16.1.1",11)==null&&RoomDirectory.subnetBroadcast("192.168.1.2",31)==null&&RoomDirectory.subnetBroadcast("192.168.1.255",24)==null,"reject public or invalid subnet");
        check("192.168.49.1".equals(RoomDirectory.p2pOwnerAddress("192.168.49.1"))&&RoomDirectory.p2pOwnerAddress("127.0.0.1")==null&&RoomDirectory.p2pOwnerAddress("fe80::1")==null,"P2P owner IPv4 validation");
        check(RoomDirectory.p2pPeerAddress("02:11:22:33:44:55")&&!RoomDirectory.p2pPeerAddress("01:11:22:33:44:55")&&!RoomDirectory.p2pPeerAddress("ff:ff:ff:ff:ff:ff")&&!RoomDirectory.p2pPeerAddress("00:00:00:00:00:00"),"P2P peer identity validation");
        check(RoomDirectory.p2pPeerLabel("  device\n\u202e name  ").equals("device name")&&RoomDirectory.p2pPeerLabel(null).isEmpty(),"untrusted peer label");
        List<RoomDirectory.Found> found=RoomDirectory.discovery("192.168.1.1\t27851\t2\t8\tsandbox\t1\n192.168.1.1\t27851\t2\t8\tsandbox\t1\n192.168.1.2\tbad\t2\t8\tduel\t0\n192.168.1.3\t27851\t9\t8\tsandbox\t0\n192.168.1.4\t27851\t2\t8\tunknown\t0\n");
        check(found.size()==1&&found.get(0).endpoint.protectedRoom&&found.get(0).players==2,"discovery validation");
        List<RoomDirectory.Found> shared=RoomDirectory.discovery("192.168.1.1\t27851\t1\t5\tShared editor\t1\n192.168.1.1\t27851\t2\t8\tsandbox\t0\n192.168.1.2\t27851\t0\t5\tShared editor\t0\n192.168.1.3\t27851\t2\t8\tShared editor\t0\n");
        check(shared.size()==2&&shared.get(0).endpoint.shared&&shared.get(0).endpoint.protectedRoom&&!shared.get(1).endpoint.shared,"shared discovery routes and occupancy");
        List<RoomDirectory.Found> highland=RoomDirectory.discovery("192.168.1.1\t27851\t2\t4\tHighland capture 2x2\t0\n192.168.1.2\t27851\t2\t2\tHighland capture 2x2\t0\n");
        check(highland.size()==1&&highland.get(0).mode.equals("Highland capture 2x2"),"large capture discovery and capacity");
        RoomDirectory d=RoomDirectory.parse("");
        RoomDirectory.Endpoint g=RoomDirectory.Endpoint.create("192.168.1.1",27851,false,true),e=RoomDirectory.Endpoint.create("192.168.1.1",27851,true,false);
        d.record(g,10);d.toggle(g.id());d.record(e,20);d.record(g,30);
        check(d.entries.size()==2&&d.entries.get(0).favorite&&d.entries.get(0).lastSuccess==30,"favorite and separate room types");
        String encoded=d.encode();check(!encoded.contains("CVLAN1")&&!encoded.contains("CVEDIT1"),"metadata only");
        RoomDirectory parsed=RoomDirectory.parse(encoded);
        check(parsed.encode().equals(encoded),"roundtrip");
        parsed.clearRecent();check(parsed.entries.size()==1&&parsed.entries.get(0).favorite,"protect favorite");
        for(int i=0;i<40;i++)parsed.record(RoomDirectory.Endpoint.create("10.0.0."+i,27851,false,false),100+i);
        check(parsed.entries.size()==RoomDirectory.LIMIT&&parsed.entries.get(0).favorite,"bounded history");
        parsed.remove(g.id());check(parsed.entries.size()==RoomDirectory.LIMIT-1,"remove");
        check(RoomDirectory.parse("G\t192.168.1.1\t27851\t1\t10\t0\textra").entries.isEmpty(),"reject extra secret field");
        System.out.println("Room discovery and credential-free history passed");
    }
}
