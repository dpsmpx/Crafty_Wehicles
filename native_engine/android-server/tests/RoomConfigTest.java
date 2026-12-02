package com.dpsmpx.craftyvehicles.server;
public final class RoomConfigTest {
    private static void check(boolean value){if(!value)throw new AssertionError();}
    public static void main(String[] args){
        RoomConfig c=new RoomConfig(27851,8,30,3,false,true,false);
        check(c.capacity==4&&!c.discover&&!c.lan);
        check(new RoomConfig(27851,8,30,5,true,true,false).capacity==2);
        boolean invalidRace=false;
        try{new RoomConfig(27851,8,30,5,true,true,true);}catch(IllegalArgumentException e){invalidRace=true;}
        check(invalidRace);
        check(new RoomConfig(1024,1,0,1,true,true,true).custom);
        int rejected=0;
        try{new RoomConfig(1023,1,0,0,false,false,false);}catch(IllegalArgumentException e){rejected++;}
        try{new RoomConfig(27851,1,31,0,false,false,false);}catch(IllegalArgumentException e){rejected++;}
        try{new RoomConfig(27851,1,0,2,false,false,true);}catch(IllegalArgumentException e){rejected++;}
        check(rejected==3);
        check(RoomConfig.validInvite(null)&&RoomConfig.validInvite("")&&!RoomConfig.validInvite("short"));
        check(RoomConfig.validInvite("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
        RunRequests gate=new RunRequests();gate.reset(1);
        check(gate.beginHistory(1)&&!gate.beginHistory(1)&&!gate.beginHistory(2));
        gate.reset(2);check(!gate.finishHistory(1)&&gate.beginHistory(2));
        check(!gate.finishHistory(1)&&gate.finishHistory(2)&&!gate.finishHistory(2)&&gate.beginHistory(2));
        System.out.println("Server room configuration checks passed");
    }
}
