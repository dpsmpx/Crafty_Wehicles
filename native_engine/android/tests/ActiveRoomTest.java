package com.dpsmpx.craftyvehicles.nativepreview;
public final class ActiveRoomTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        ActiveRoom.Game host=ActiveRoom.Game.parse("LAN_ROOM1\n1\t1\t1\t0\tconnected\t4\t2\t1\t1\t0\t0\n1\t0\t1\t1\n2\t1\t0\t2\n");
        check(host!=null&&host.admin()&&host.canVote()&&host.voted()&&!host.canKick(host.players.get(0))&&host.canKick(host.players.get(1)),"host and detached guest");
        ActiveRoom.Game guest=ActiveRoom.Game.parse("LAN_ROOM1\n0\t1\t2\t-1\tconnected\t4\t2\t2\t1\t0\t0\n1\t0\t1\t1\n2\t0\t0\t2\n");
        check(guest!=null&&!guest.admin()&&!guest.canVote()&&!guest.canKick(guest.players.get(0)),"guest privileges");
        check(ActiveRoom.Game.parse("LAN_ROOM1\n0\t1\t2\t0\tconnected\t4\t2\t2\t1\t0\t0\n")==null,"reject guest admin bit");
        check(ActiveRoom.Game.parse("LAN_ROOM1\n1\t1\t1\t0\tconnected\t1\t0\t0\t0\t0\t0\n1\t0\t0\t0\n2\t0\t0\t0\n")==null,"capacity");
        ActiveRoom.Game builder=ActiveRoom.Game.parse("LAN_ROOM1\n0\t1\t2\t-1\tconnected\t4\t0\t0\t0\t0\t0\t1\t2\n2\t0\t0\t0\n");
        check(builder!=null&&builder.guestBuild&&builder.buildStatus==2&&!builder.admin(),"guest building distinct from administration");
        check(ActiveRoom.Game.parse("LAN_ROOM1\n0\t1\t2\t-1\tconnected\t4\t2\t2\t1\t0\t0\t1\t0\n")==null,"no competitive build grant");
        ActiveRoom.Game acl=ActiveRoom.Game.parse("LAN_ROOM1\n1\t1\t1\t0\tconnected\t4\t0\t0\t0\t0\t0\t0\t0\n1\t0\t0\t0\t0\n2\t0\t0\t0\t1\n");
        check(acl!=null&&acl.players.get(1).canBuild&&!acl.players.get(0).canBuild,"individual permission");
        ActiveRoom.Game highland=ActiveRoom.Game.parse("LAN_ROOM1\n1\t1\t1\t0\tconnected\t4\t7\t1\t1\t0\t0\n1\t0\t0\t1\n");
        check(highland!=null&&highland.canVote()&&highland.mode().equals("Highland capture 2x2"),"large capture room identity");
        ActiveRoom.Shared privateDraft=ActiveRoom.Shared.parse("SHARED_UI1\n0\t0\t0\t0\t0\t0\t0\t0\t0\n");
        check(privateDraft!=null&&!privateDraft.active(),"private");
        ActiveRoom.Shared shared=ActiveRoom.Shared.parse("SHARED_UI1\n1\t1\t0\t0\t1\t3\t3\t2\t0\nHost");
        check(shared!=null&&shared.host()&&shared.publish()&&shared.pullLatest(),"ready host");
        ActiveRoom.Shared conflict=ActiveRoom.Shared.parse("SHARED_UI1\n2\t1\t0\t1\t0\t4\t3\t0\t0\nGuest");
        check(conflict!=null&&!conflict.host()&&!conflict.publish()&&conflict.pullLatest(),"pull required");
        check(ActiveRoom.Shared.parse("SHARED_UI1\n2\t1\t0\t0\t0\t4\t4\t2\t0\nGuest")==null,"no fabricated guest count");
        check(host.mode().equals("Teams 2x2")&&host.phaseLabel().equals("Waiting")&&guest.phaseLabel().equals("Running"),"stable mode and phase labels");
        String prefix="LAN_ROOM1\n1\t1\t1\t0\tconnected\t4\t2\t1\t1\t0\t0";
        check(ActiveRoom.Game.parse(prefix+"\n1\t0\t1\t1\t0\textra\n")==null,"reject excess player fields");
        check(ActiveRoom.Game.parse(prefix+"\t0\t0\textra\n")==null,"reject excess header fields");
        check(ActiveRoom.Game.parse(prefix+"\n\n\n\n\n\n\n\n\n\n\n\n")==null,"reject excess lines");
        String sharedPrefix="SHARED_UI1\n1\t1\t0\t0\t1\t";
        check(ActiveRoom.Shared.parse(sharedPrefix+"18446744073709551615\t3\t2\t0\nHost")!=null,"maximum unsigned revision");
        check(ActiveRoom.Shared.parse(sharedPrefix+"18446744073709551616\t3\t2\t0\nHost")==null,"unsigned revision overflow");
        check(ActiveRoom.Shared.parse(sharedPrefix+"03\t3\t2\t0\nHost")==null,"noncanonical revision");
        check(ActiveRoom.Shared.parse(sharedPrefix+"3\t3\t2\t0\textra\nHost")==null,"reject excess shared fields");
        System.out.println("Active room roles, roster and shared workspace states passed");
    }
}
