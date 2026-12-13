package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;
import java.util.regex.Pattern;

// A local, typed view of existing authoritative room state, not a wire message.
final class ActiveRoom {
    private static final String[] MODES={"Sandbox","Duel","Teams 2x2","Service duel","Sprint race","Capture 2x2","Slalom race","Highland capture 2x2"};
    private static final String[] PHASES={"Waiting for game status","Waiting","Running","Team 1 wins","Team 2 wins","Draw"};
    private static final Pattern STATUS=Pattern.compile("reconnecting|disconnected|resynchronizing|connected|connecting");
    private static final Pattern REVISION=Pattern.compile("0|[1-9][0-9]{0,19}");
    static boolean bit(String x){if(!"0".equals(x)&&!"1".equals(x))throw new IllegalArgumentException("bit");return x.equals("1");}
    static int number(String x,int min,int max){int n=Integer.parseInt(x);if(n<min||n>max)throw new IllegalArgumentException("range");return n;}
    static final class Player {
        final int id,team;final boolean detached,ready,canBuild;
        Player(int id,boolean detached,boolean ready,int team,boolean canBuild){this.id=id;this.detached=detached;this.ready=ready;this.team=team;this.canBuild=canBuild;}
    }
    static final class Game {
        final boolean host,connected,cooperative,guestBuild;
        final int buildStatus;
        final int local,lock,capacity,competition,phase,round,countdown;
        final String status;
        final List<Player> players;
        Game(boolean host,boolean connected,int local,int lock,String status,int capacity,int competition,int phase,int round,int countdown,boolean cooperative,List<Player> players,boolean guestBuild,int buildStatus){
            this.host=host;this.connected=connected;this.local=local;this.lock=lock;this.status=status;this.capacity=capacity;this.competition=competition;this.phase=phase;
            this.round=round;this.countdown=countdown;this.cooperative=cooperative;this.players=Collections.unmodifiableList(new ArrayList<>(players));this.guestBuild=guestBuild;this.buildStatus=buildStatus;
        }
        boolean admin(){return host&&connected&&lock>=0;}
        boolean canKick(Player p){return admin()&&p.id!=local;}
        boolean canVote(){return connected&&competition>0&&(phase==1||phase>=3);}
        boolean voted(){for(Player p:players)if(p.id==local)return p.ready;return false;}
        String mode(){return cooperative?"Cargo co-op":MODES[competition];}
        String phaseLabel(){return PHASES[phase];}
        static Game parse(String text){
            if(text==null||text.length()>4096||!text.startsWith("LAN_ROOM1\n"))return null;
            String[] lines=text.split("\n",12);if(lines.length<3||lines.length>11)return null;
            String[] h=lines[1].split("\t",14);if(h.length!=11&&h.length!=13)return null;
            try{
                boolean host=bit(h[0]),connected=bit(h[1]),coop=bit(h[10]);
                int local=number(h[2],0,1000000),lock=number(h[3],-1,1),capacity=number(h[5],0,8),competition=number(h[6],0,7),phase=number(h[7],0,5),round=number(h[8],0,Integer.MAX_VALUE),countdown=number(h[9],0,360);
                if((!host||!connected)&&lock!=-1||!STATUS.matcher(h[4]).matches()||connected&&local==0)return null;
                boolean guestBuild=h.length==13&&bit(h[11]);int buildStatus=h.length==13?number(h[12],0,3):0;
                if((!connected||coop||competition!=0)&&(guestBuild||buildStatus!=0))return null;
                ArrayList<Player> players=new ArrayList<>();Set<Integer> ids=new HashSet<>();
                for(int i=2;i<lines.length;i++){
                    if(i==lines.length-1&&lines[i].isEmpty())continue;
                    String[] row=lines[i].split("\t",6);if(row.length!=4&&row.length!=5)return null;
                    int id=number(row[0],1,1000000);if(!ids.add(id)||players.size()>=capacity)return null;
                    boolean canBuild=row.length==5&&bit(row[4]);
                    if(canBuild&&(!host||!connected||id==local||coop||competition!=0))return null;
                    players.add(new Player(id,bit(row[1]),bit(row[2]),number(row[3],0,2),canBuild));
                }
                return new Game(host,connected,local,lock,h[4],capacity,competition,phase,round,countdown,coop,players,guestBuild,buildStatus);
            }catch(IllegalArgumentException ex){return null;}
        }
    }
    static final class Shared {
        final int role,participants;final boolean ready,pending,pull,automatic,reconnecting;
        final String revision,base,status;
        Shared(int role,boolean ready,boolean pending,boolean pull,boolean automatic,String revision,String base,int participants,boolean reconnecting,String status){
            this.role=role;this.ready=ready;this.pending=pending;this.pull=pull;this.automatic=automatic;this.revision=revision;this.base=base;this.participants=participants;this.reconnecting=reconnecting;this.status=status;
        }
        boolean host(){return role==1;}
        boolean active(){return role!=0;}
        boolean publish(){return active()&&ready&&!pending&&!pull&&!"0".equals(base);}
        boolean pullLatest(){return active()&&ready&&!pending;}
        static Shared parse(String text){
            if(text==null||text.length()>4096||!text.startsWith("SHARED_UI1\n"))return null;
            String[] lines=text.split("\n",3);if(lines.length!=3)return null;
            String[] h=lines[1].split("\t",10);if(h.length!=9)return null;
            try{
                int role=number(h[0],0,2),participants=number(h[7],0,5);
                boolean ready=bit(h[1]),pending=bit(h[2]),pull=bit(h[3]),automatic=bit(h[4]),reconnecting=bit(h[8]);
                if(!REVISION.matcher(h[5]).matches()||!REVISION.matcher(h[6]).matches())return null;
                Long.parseUnsignedLong(h[5]);Long.parseUnsignedLong(h[6]);
                if(role==0&&(ready||pending||pull||automatic||reconnecting||participants!=0||!h[5].equals("0")||!h[6].equals("0")))return null;
                if(role!=1&&participants!=0)return null;
                return new Shared(role,ready,pending,pull,automatic,h[5],h[6],participants,reconnecting,lines[2]);
            }catch(IllegalArgumentException ex){return null;}
        }
    }
}
