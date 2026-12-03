package com.dpsmpx.craftyvehicles.server;
public final class ServerDashboardTest {
    static void check(boolean ok){if(!ok)throw new AssertionError();}
    public static void main(String[] args){
        String head="SERVER_UI1\t27851\t4\t1\t1\t0\t128\t1\t0";
        ServerDashboard d=ServerDashboard.parse(head+"\n1\t0\n3\t1");
        check(d!=null&&d.locked&&d.protectedRoom&&!d.discovery&&d.connected()==1&&d.players.size()==2&&d.contains(3)&&!d.contains(2));
        check(ServerDashboard.parse(head)!=null);
        check(ServerDashboard.parse(head+"\n1\t0\n1\t1")==null);
        check(ServerDashboard.parse(head+"\n3\t0\n1\t0")==null);
        check(ServerDashboard.parse(head+"\n1\t2")==null);
        check(ServerDashboard.parse(head+"\n0\t0")==null);
        check(ServerDashboard.parse(head+"\n1\t0\n2\t0\n3\t0\n4\t0\n5\t0")==null);
        check(ServerDashboard.parse(head.replace("27851","0"))==null);
        check(ServerDashboard.parse(head.replace("128","4194305"))==null);
        check(ServerDashboard.canStart(0,true,false)&&!ServerDashboard.canStart(0,false,false)&&!ServerDashboard.canStart(0,true,true));
        check(!ServerDashboard.canStop(0)&&ServerDashboard.canStop(1)&&ServerDashboard.canStop(2)&&!ServerDashboard.canStop(3));
        System.out.println("Server dashboard snapshot and action guards passed");
    }
}
