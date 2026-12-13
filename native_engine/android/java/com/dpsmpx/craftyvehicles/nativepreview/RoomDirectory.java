package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;
import java.util.regex.Pattern;

// No key, invitation, raw JSON or credential field is representable here.
// Discovery advertisements are unverified and never enter recent history.
final class RoomDirectory {
    // One worker and at most one pending scan per activity. Reopening the room
    // browser cancels old work rather than creating an unbounded set of sockets.
    static final class Scan {
        interface Scanner {String run(java.util.concurrent.atomic.AtomicBoolean cancelled);}
        private static final class Job {
            final java.util.concurrent.atomic.AtomicBoolean cancelled=new java.util.concurrent.atomic.AtomicBoolean();
            final Scanner scanner;final java.util.function.Consumer<String> done;
            Job(Scanner scanner,java.util.function.Consumer<String> done){this.scanner=scanner;this.done=done;}
        }
        private Job active,pending;
        private Thread worker;
        synchronized void cancel(){
            if(active!=null)active.cancelled.set(true);
            if(pending!=null)pending.cancelled.set(true);
            pending=null;
        }
        synchronized void start(Scanner scanner,java.util.function.Consumer<String> done){
            cancel();pending=new Job(scanner,done);
            if(worker==null){worker=new Thread(this::run,"CV-LAN-discovery");worker.start();}
        }
        private void run(){
            for(;;){
                Job job;
                synchronized(this){
                    if(pending==null){worker=null;return;}
                    job=pending;pending=null;active=job;
                }
                String result;
                try{result=job.scanner.run(job.cancelled);}
                catch(RuntimeException|LinkageError ex){result="ERROR: discovery failed";}
                synchronized(this){
                    active=null;
                    // Delivery only posts a UI event; generation/owner checks on
                    // the UI thread still guard against a later cancellation.
                    if(!job.cancelled.get())job.done.accept(result);
                }
            }
        }
    }
    enum Filter {
        ALL,GAME,EDITOR;
        boolean accepts(Endpoint e){return this==ALL||(this==EDITOR)==e.shared;}
    }
    static List<Found> filtered(List<Found> rooms,Filter filter){
        ArrayList<Found> out=new ArrayList<>();
        for(Found room:rooms)if(filter.accepts(room.endpoint))out.add(room);
        return out;
    }
    static final int LIMIT=32;
    private static final Pattern PEER_ADDRESS=Pattern.compile("(?i)[0-9a-f]{2}(:[0-9a-f]{2}){5}");
    private static final Pattern PEER_CONTROL=Pattern.compile("[\\p{Cntrl}\\p{Cf}]");
    private static final Pattern MODE=Pattern.compile("sandbox|co-op|duel|teams 2x2|service duel|sprint race|capture 2x2|slalom race|Highland capture 2x2|Shared editor");
    static final class Endpoint {
        final String ip;final int port;final boolean shared,protectedRoom;
        private final String id,display;
        Endpoint(String ip,int port,boolean shared,boolean protectedRoom){
            this.ip=ip;this.port=port;this.shared=shared;this.protectedRoom=protectedRoom;
            display=ip+":"+port;id=(shared?"E":"G")+":"+display;
        }
        static Endpoint create(String ip,int port,boolean shared,boolean protectedRoom){
            return validAddress(ip)&&port>=1024&&port<=65535?new Endpoint(ip,port,shared,protectedRoom):null;
        }
        String id(){return id;}
        String display(){return display;}
    }
    static boolean validAddress(String ip){return ipv4(ip)>=0;}
    // Canonical ASCII dotted decimal, identical to the previous strict
    // regex rules. A negative sentinel cannot overlap a valid IPv4 value.
    private static long ipv4(String ip){
        if(ip==null||ip.length()<7||ip.length()>15)return -1;
        long result=0;
        int offset=0;
        for(int part=0;part<4;part++){
            int begin=offset,value=0;
            while(offset<ip.length()&&ip.charAt(offset)!='.'){
                char c=ip.charAt(offset);
                if(c<'0'||c>'9'||offset-begin>=3||(offset>begin&&ip.charAt(begin)=='0'))return -1;
                value=value*10+c-'0';offset++;
            }
            if(offset==begin||value>255||(part==0&&(value==0||value>=224)))return -1;
            result=(result<<8)|value;
            if(part<3){if(offset==ip.length())return -1;offset++;}
            else if(offset!=ip.length())return -1;
        }
        return result;
    }
    private static boolean privateAddress(long n){
        return (n&0xff000000L)==0x0a000000L||(n&0xfff00000L)==0xac100000L||
            (n&0xffff0000L)==0xc0a80000L||(n&0xffff0000L)==0xa9fe0000L;
    }
    // Compute directed broadcast from an actual local interface and prefix.
    // /31 and /32 are point-to-point/host routes, not broadcast networks.
    static String subnetBroadcast(String address,int prefix){
        if(prefix<8||prefix>30)return null;
        long ip=ipv4(address);
        if(ip<0)return null;
        long mask=(0xffffffffL<<(32-prefix))&0xffffffffL;
        long network=ip&mask,broadcast=network|(~mask&0xffffffffL);
        if(!privateAddress(ip)||!privateAddress(network)||!privateAddress(broadcast)||
            ip==network||ip==broadcast)return null;
        return ((broadcast>>24)&255)+"."+((broadcast>>16)&255)+"."+((broadcast>>8)&255)+"."+(broadcast&255);
    }
    static String broadcastTargets(){
        TreeSet<String> targets=new TreeSet<>();
        try{
            Enumeration<java.net.NetworkInterface> interfaces=java.net.NetworkInterface.getNetworkInterfaces();
            while(interfaces!=null&&interfaces.hasMoreElements()){
                java.net.NetworkInterface network=interfaces.nextElement();
                if(!network.isUp()||network.isLoopback()||network.isPointToPoint())continue;
                for(java.net.InterfaceAddress row:network.getInterfaceAddresses()){
                    if(!(row.getAddress() instanceof java.net.Inet4Address)||row.getBroadcast()==null)continue;
                    String target=subnetBroadcast(row.getAddress().getHostAddress(),row.getNetworkPrefixLength());
                    if(target!=null&&target.equals(row.getBroadcast().getHostAddress())&&targets.size()<8)targets.add(target);
                }
            }
        }catch(java.net.SocketException|SecurityException ignored){}
        return String.join("\n",targets);
    }
    static String p2pOwnerAddress(String ip){
        return validAddress(ip)&&!ip.startsWith("127.")&&!ip.startsWith("169.254.")?ip:null;
    }
    static boolean p2pPeerAddress(String address){
        return address!=null&&PEER_ADDRESS.matcher(address).matches()&&
            !address.equals("00:00:00:00:00:00")&&!address.equalsIgnoreCase("ff:ff:ff:ff:ff:ff")&&
            (Integer.parseInt(address.substring(0,2),16)&1)==0;
    }
    static String p2pPeerLabel(String name){
        if(name==null)return "";
        String clean=PEER_CONTROL.matcher(name).replaceAll("").trim();
        return clean.length()<=64?clean:clean.substring(0,64);
    }
    static final class Found {
        final Endpoint endpoint;final int players,capacity;final String mode;
        Found(Endpoint endpoint,int players,int capacity,String mode){this.endpoint=endpoint;this.players=players;this.capacity=capacity;this.mode=mode;}
        boolean full(){return players>=capacity;}
    }
    static List<Found> discovery(String raw){
        ArrayList<Found> out=new ArrayList<>();Set<String> seen=new HashSet<>();
        if(raw==null||raw.length()>32768)return out;
        for(int offset=0;offset<raw.length()&&out.size()<64;){
            int end=raw.indexOf('\n',offset);
            if(end<0)end=raw.length();
            String[] f=raw.substring(offset,end).split("\t",7);
            offset=end+1;
            if(f.length!=6||!MODE.matcher(f[4]).matches()||(!f[5].equals("0")&&!f[5].equals("1")))continue;
            try{
                int port=Integer.parseInt(f[1]),players=Integer.parseInt(f[2]),capacity=Integer.parseInt(f[3]);
                boolean shared=f[4].equals("Shared editor");
                Endpoint e=Endpoint.create(f[0],port,shared,f[5].equals("1"));
                if(e==null||capacity<1||capacity>8||players<0||players>capacity||
                    (shared&&(capacity!=5||players<1))||(f[4].equals("Highland capture 2x2")&&capacity!=4)||!seen.add(e.id()))continue;
                out.add(new Found(e,players,capacity,f[4]));
            }catch(NumberFormatException ignored){}
        }
        Collections.sort(out,(a,b)->Boolean.compare(a.full(),b.full()));
        return out;
    }
    static final class Recent {
        final Endpoint endpoint;final long lastSuccess;final boolean favorite;
        Recent(Endpoint endpoint,long lastSuccess,boolean favorite){this.endpoint=endpoint;this.lastSuccess=lastSuccess;this.favorite=favorite;}
    }
    // A render-local grouping snapshot; persistence always rereads latest history.
    static final class HistoryGroups {
        final List<Recent> favorites,recent;
        HistoryGroups(List<Recent> source){
            ArrayList<Recent> stars=new ArrayList<>(),others=new ArrayList<>();
            for(Recent item:source)(item.favorite?stars:others).add(item);
            favorites=Collections.unmodifiableList(stars);recent=Collections.unmodifiableList(others);
        }
        List<Recent> group(boolean favorite){return favorite?favorites:recent;}
        boolean isEmpty(){return favorites.isEmpty()&&recent.isEmpty();}
    }
    final ArrayList<Recent> entries=new ArrayList<>();
    static RoomDirectory parse(String raw){
        RoomDirectory d=new RoomDirectory();Set<String> seen=new HashSet<>();
        if(raw==null||raw.length()>8192)return d;
        for(int offset=0;offset<raw.length()&&d.entries.size()<LIMIT;){
            int end=raw.indexOf('\n',offset);
            if(end<0)end=raw.length();
            String[] p=raw.substring(offset,end).split("\t",7);
            offset=end+1;
            if(p.length!=6||(!p[0].equals("G")&&!p[0].equals("E"))||(!p[3].equals("0")&&!p[3].equals("1"))||(!p[5].equals("0")&&!p[5].equals("1")))continue;
            try{
                Endpoint e=Endpoint.create(p[1],Integer.parseInt(p[2]),p[0].equals("E"),p[3].equals("1"));
                long when=Long.parseLong(p[4]);
                if(e==null||when<=0||!seen.add(e.id()))continue;
                d.entries.add(new Recent(e,when,p[5].equals("1")));
            }catch(NumberFormatException ignored){}
        }
        d.sort();return d;
    }
    private void sort(){Collections.sort(entries,(a,b)->{
        int favorite=Boolean.compare(b.favorite,a.favorite);return favorite!=0?favorite:Long.compare(b.lastSuccess,a.lastSuccess);
    });}
    void record(Endpoint e,long when){
        if(e==null||when<=0)return;
        boolean favorite=false;
        for(int i=0;i<entries.size();i++)if(entries.get(i).endpoint.id().equals(e.id())){favorite=entries.remove(i).favorite;break;}
        if(entries.size()>=LIMIT){
            int remove=-1;for(int i=entries.size()-1;i>=0;i--)if(!entries.get(i).favorite){remove=i;break;}
            if(remove<0)return;entries.remove(remove);
        }
        entries.add(new Recent(e,when,favorite));sort();
    }
    void toggle(String id){
        for(int i=0;i<entries.size();i++){
            Recent old=entries.get(i);if(old.endpoint.id().equals(id)){entries.set(i,new Recent(old.endpoint,old.lastSuccess,!old.favorite));break;}
        }
        sort();
    }
    void remove(String id){for(int i=entries.size()-1;i>=0;i--)if(entries.get(i).endpoint.id().equals(id))entries.remove(i);}
    void clearRecent(){for(int i=entries.size()-1;i>=0;i--)if(!entries.get(i).favorite)entries.remove(i);}
    String encode(){
        StringBuilder out=new StringBuilder();
        for(Recent item:entries){
            Endpoint e=item.endpoint;
            out.append(e.shared?"E":"G").append('\t').append(e.ip).append('\t').append(e.port).append('\t').append(e.protectedRoom?1:0).append('\t').append(item.lastSuccess).append('\t').append(item.favorite?1:0).append('\n');
        }
        return out.toString();
    }
}
