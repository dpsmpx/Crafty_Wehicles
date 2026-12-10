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
        check(new RoomConfig(27851,1,30,6,true,true,false).capacity==4);
        check(RoomConfig.matchCapacity(3)==4&&RoomConfig.matchCapacity(5)==2&&RoomConfig.matchCapacity(6)==4);
        boolean invalidCapture=false;
        try{new RoomConfig(27851,8,30,6,true,true,true);}catch(IllegalArgumentException e){invalidCapture=true;}
        check(invalidCapture);
        check(new RoomConfig(27851,8,30,7,true,true,false).capacity==2);
        boolean invalidSlalom=false;
        try{new RoomConfig(27851,8,30,7,true,true,true);}catch(IllegalArgumentException e){invalidSlalom=true;}
        check(invalidSlalom);
        for(int mode=8;mode<=10;mode++){
            RoomConfig highland=new RoomConfig(27851,1,30,mode,true,true,false);
            check(highland.mode==mode&&highland.capacity==(mode==8?2:4)&&highland.discover);
            boolean invalidHighland=false;
            try{new RoomConfig(27851,8,30,mode,true,true,true);}catch(IllegalArgumentException e){invalidHighland=true;}
            check(invalidHighland);
        }
        boolean unknownMode=false;
        try{new RoomConfig(27851,8,30,11,true,true,false);}catch(IllegalArgumentException e){unknownMode=true;}
        check(unknownMode);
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
