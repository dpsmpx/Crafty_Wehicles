package com.dpsmpx.craftyvehicles.server;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

// Typed local UI data; never parse localized diagnostic text for authority.
final class ServerDashboard {
    static final class Player {
        final int id;final boolean reserved;
        Player(int id,boolean reserved){this.id=id;this.reserved=reserved;}
    }
    final int port,capacity,segments;
    final boolean locked,protectedRoom,discovery,journalFailed;
    final long journalBytes;
    final List<Player> players;
    private ServerDashboard(int port,int capacity,boolean locked,boolean protectedRoom,boolean discovery,long bytes,int segments,boolean failed,List<Player> players){
        this.port=port;this.capacity=capacity;this.locked=locked;this.protectedRoom=protectedRoom;this.discovery=discovery;
        journalBytes=bytes;this.segments=segments;journalFailed=failed;this.players=Collections.unmodifiableList(new ArrayList<>(players));
    }
    int connected(){int n=0;for(Player p:players)if(!p.reserved)n++;return n;}
    boolean contains(int id){for(Player p:players)if(p.id==id)return true;return false;}
    private static boolean bit(String s){if(!"0".equals(s)&&!"1".equals(s))throw new IllegalArgumentException();return "1".equals(s);}
    private static int bounded(String s,int min,int max){if(!s.matches("[0-9]{1,10}"))throw new IllegalArgumentException();int v=Integer.parseInt(s);if(v<min||v>max)throw new IllegalArgumentException();return v;}
    static ServerDashboard parse(String raw){
        if(raw==null||raw.length()>1024)return null;
        String[] lines=raw.split("\n",-1),f=lines[0].split("\t",-1);
        if(lines.length>9||f.length!=9||!"SERVER_UI1".equals(f[0]))return null;
        try{
            int port=bounded(f[1],1,65535),capacity=bounded(f[2],1,8),segments=bounded(f[7],0,4);
            long bytes=bounded(f[6],0,4*1024*1024);
            if(lines.length-1>capacity)return null;
            List<Player> players=new ArrayList<>();int last=0;
            for(int i=1;i<lines.length;i++){
                String[] row=lines[i].split("\t",-1);
                if(row.length!=2)return null;
                int id=bounded(row[0],1,1000000);if(id<=last)return null;last=id;
                players.add(new Player(id,bit(row[1])));
            }
            return new ServerDashboard(port,capacity,bit(f[3]),bit(f[4]),bit(f[5]),bytes,segments,bit(f[8]),players);
        }catch(IllegalArgumentException ex){return null;}
    }
    // One primary action: idle starts, starting/running stops, stopping waits.
    static boolean canStart(int state,boolean connected,boolean busy){return state==0&&connected&&!busy;}
    static boolean canStop(int state){return state==1||state==2;}
}
