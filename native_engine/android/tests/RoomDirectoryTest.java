package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.*;
public final class RoomDirectoryTest {
    static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    static void await(CountDownLatch latch,String name){
        try{check(latch.await(5,TimeUnit.SECONDS),name);}
        catch(InterruptedException ex){Thread.currentThread().interrupt();throw new AssertionError(name,ex);}
    }
    static void scanLifecycle(){
        RoomDirectory.Scan scan=new RoomDirectory.Scan();
        CountDownLatch entered=new CountDownLatch(1),release=new CountDownLatch(1),latestDone=new CountDownLatch(1);
        AtomicReference<AtomicBoolean> oldToken=new AtomicReference<>();
        AtomicInteger calls=new AtomicInteger(),stale=new AtomicInteger(),parallel=new AtomicInteger();
        AtomicReference<String> result=new AtomicReference<>();
        scan.start(token->{
            oldToken.set(token);parallel.incrementAndGet();entered.countDown();
            await(release,"release old worker");parallel.decrementAndGet();return "old";
        },value->stale.incrementAndGet());
        try{
            await(entered,"first scan entered");
            scan.cancel();check(oldToken.get().get(),"closing browser cancels active token");
            for(int i=0;i<100;i++)scan.start(token->{calls.incrementAndGet();return "stale";},value->stale.incrementAndGet());
            scan.start(token->{
                check(parallel.get()==0,"single worker");
                calls.incrementAndGet();return "latest";
            },value->{result.set(value);latestDone.countDown();});
        }finally{release.countDown();}
        await(latestDone,"latest scan delivered");
        check(calls.get()==1&&stale.get()==0&&"latest".equals(result.get()),"only latest pending work runs");
        CountDownLatch errorDone=new CountDownLatch(1),recovered=new CountDownLatch(1);
        scan.start(token->{throw new IllegalStateException("fixture");},value->{result.set(value);errorDone.countDown();});
        await(errorDone,"scan failure delivered");check(result.get().startsWith("ERROR:"),"scan failure sanitized");
        scan.start(token->"recovered",value->{result.set(value);recovered.countDown();});
        await(recovered,"worker restarts");check("recovered".equals(result.get()),"scan recovery");
        scan.cancel();
    }
    // Independent copy of the previous canonical address rules.
    static boolean referenceAddress(String ip){
        if(ip==null||ip.length()<7||ip.length()>15)return false;
        String[] parts=ip.split("\\.",-1);if(parts.length!=4)return false;
        for(int i=0;i<4;i++){
            String p=parts[i];if(!p.matches("0|[1-9][0-9]{0,2}"))return false;
            int value=Integer.parseInt(p);if(value>255||(i==0&&(value==0||value>=224)))return false;
        }
        return true;
    }
    static void addressParity(){
        Random random=new Random(122026);
        for(int i=0;i<10000;i++){
            String ip=random.nextInt(300)+"."+random.nextInt(300)+"."+random.nextInt(300)+"."+random.nextInt(300);
            check(RoomDirectory.validAddress(ip)==referenceAddress(ip),"numeric address parity "+ip);
            int position=random.nextInt(ip.length()+1);
            String altered=ip.substring(0,position)+"0. +\u0661".charAt(random.nextInt(5))+ip.substring(position);
            check(RoomDirectory.validAddress(altered)==referenceAddress(altered),"mutated address parity "+altered);
        }
        for(String ip:new String[]{null,"1.2.3.4.","1.2.3.","1.2..4","1.2.3.4.5","223.255.255.255","224.0.0.0","1.2.3.00","1.2.3.\u0661"})
            check(RoomDirectory.validAddress(ip)==referenceAddress(ip),"boundary parity "+ip);
    }
    public static void main(String[] args){
        addressParity();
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
        List<RoomDirectory.Found> ordered=RoomDirectory.discovery("192.168.1.1\t27851\t2\t2\tduel\t0\n192.168.1.2\t27853\t1\t5\tShared editor\t1\n192.168.1.3\t27851\t1\t8\tsandbox\t0\n192.168.1.4\t27853\t5\t5\tShared editor\t0\n");
        check(ordered.size()==4&&ordered.get(0).endpoint.shared&&!ordered.get(0).full()&&!ordered.get(1).full()&&
            ordered.get(2).full()&&!ordered.get(2).endpoint.shared&&ordered.get(3).full()&&ordered.get(3).endpoint.shared,"available rooms first, stable full-room ordering");
        check(RoomDirectory.filtered(ordered,RoomDirectory.Filter.ALL).equals(ordered),"all filter retains discovery ordering");
        List<RoomDirectory.Found> games=RoomDirectory.filtered(ordered,RoomDirectory.Filter.GAME),
            editors=RoomDirectory.filtered(ordered,RoomDirectory.Filter.EDITOR);
        check(games.size()==2&&!games.get(0).endpoint.shared&&!games.get(0).full()&&games.get(1).full(),"game filter");
        check(editors.size()==2&&editors.get(0).endpoint.shared&&!editors.get(0).full()&&editors.get(1).full(),"editor filter");
        check(RoomDirectory.filtered(Collections.emptyList(),RoomDirectory.Filter.EDITOR).isEmpty(),"empty filter");
        scanLifecycle();
        check(RoomDirectory.p2pOwnerAddress("169.254.1.1")==null,"reject link-local P2P owner");
        RoomDirectory d=RoomDirectory.parse("");
        RoomDirectory.Endpoint g=RoomDirectory.Endpoint.create("192.168.1.1",27851,false,true),e=RoomDirectory.Endpoint.create("192.168.1.1",27851,true,false);
        d.record(g,10);d.toggle(g.id());d.record(e,20);d.record(g,30);
        check(d.entries.size()==2&&d.entries.get(0).favorite&&d.entries.get(0).lastSuccess==30,"favorite and separate room types");
        String encoded=d.encode();check(!encoded.contains("CVLAN1")&&!encoded.contains("CVEDIT1"),"metadata only");
        RoomDirectory parsed=RoomDirectory.parse(encoded);
        check(parsed.encode().equals(encoded),"roundtrip");
        RoomDirectory.HistoryGroups groups=new RoomDirectory.HistoryGroups(parsed.entries);
        check(groups.group(true).size()==1&&groups.group(false).size()==1&&groups.group(true).get(0).endpoint.id().equals(g.id()),"group order");
        check(g.id().equals("G:192.168.1.1:27851")&&e.id().equals("E:192.168.1.1:27851")&&e.display().equals("192.168.1.1:27851"),"stable endpoint identity");
        boolean immutable=false;try{groups.group(true).clear();}catch(UnsupportedOperationException ex){immutable=true;}
        check(immutable,"immutable group");
        check(RoomDirectory.discovery("192.168.1.1\t27851\t1\t8\tsandbox\t0\textra").isEmpty(),"extra discovery field");
        check(RoomDirectory.discovery("\n192.168.1.1\t27851\t1\t8\tsandbox\t0").size()==1,"last unterminated line");
        check(RoomDirectory.parse(encoded.trim()).encode().equals(encoded),"unterminated history line");
        check(RoomDirectory.discovery(String.join("",Collections.nCopies(32769,"x"))).isEmpty(),"oversized discovery");
        parsed.clearRecent();check(parsed.entries.size()==1&&parsed.entries.get(0).favorite,"protect favorite");
        check(groups.group(false).size()==1&&!groups.isEmpty(),"snapshot retains original membership");
        for(int i=0;i<40;i++)parsed.record(RoomDirectory.Endpoint.create("10.0.0."+i,27851,false,false),100+i);
        check(parsed.entries.size()==RoomDirectory.LIMIT&&parsed.entries.get(0).favorite,"bounded history");
        parsed.remove(g.id());check(parsed.entries.size()==RoomDirectory.LIMIT-1,"remove");
        check(RoomDirectory.parse("G\t192.168.1.1\t27851\t1\t10\t0\textra").entries.isEmpty(),"reject extra secret field");
        System.out.println("Room discovery and credential-free history passed");
    }
}
