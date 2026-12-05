package com.dpsmpx.craftyvehicles.nativepreview;

import com.dpsmpx.craftyvehicles.net.LanInvitation;

public final class LanInvitationTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    public static void main(String[] args){
        String key="0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF";
        LanInvitation invite=LanInvitation.create("192.168.1.23",27851,key);
        check(invite!=null&&invite.protectedRoom(),"private");
        check(invite.endpoint().equals("192.168.1.23:27851"),"endpoint");
        check(LanInvitation.parse(" "+invite.encode()+"\n").encode().equals(invite.encode()),"round trip");
        check(invite.code.equals(key.toLowerCase(java.util.Locale.ROOT)),"canonical key");
        LanInvitation open=LanInvitation.parse("CVLAN1|10.0.0.2|1024|");
        check(open!=null&&!open.protectedRoom()&&open.encode().endsWith("|"),"open room");
        check(LanInvitation.create("172.16.0.2",65535,"")!=null,"maximum port");
        String[] invalid={"CVLAN2|10.0.0.2|27851|","CVLAN1|127.0.0.1|27851|",
            "CVLAN1|0.0.0.0|27851|","CVLAN1|224.1.1.1|27851|","CVLAN1|255.255.255.255|27851|",
            "CVLAN1|10.0.0.256|27851|","CVLAN1|10.00.0.2|27851|","CVLAN1|example.org|27851|",
            "CVLAN1|10.0.0.2|1023|","CVLAN1|10.0.0.2|65536|","CVLAN1|10.0.0.2|+27851|",
            "CVLAN1|10.0.0.2|27851|short","CVLAN1|10.0.0.2|27851||",
            "CVLAN1|10.0.0.2|27851|\nCVLAN1|10.0.0.3|27851|","https://10.0.0.2:27851",
            "CVLAN1|10.0.0.2|27851|"+key+key};
        for(String bad:invalid)check(LanInvitation.parse(bad)==null,"reject malformed");
        check(LanInvitation.parse(null)==null,"null");
        LanInvitation editor=LanInvitation.createShared("192.168.1.23",27853,key);
        check(editor!=null&&editor.sharedEditor&&editor.protectedRoom(),"private editor");
        check(editor.encode().startsWith("CVEDIT1|")&&LanInvitation.parseShared(editor.encode()).encode().equals(editor.encode()),"editor round trip");
        check(LanInvitation.parse(editor.encode())==null&&LanInvitation.parseShared(invite.encode())==null,"strict mode separation");
        check(LanInvitation.parseAny(editor.encode()).sharedEditor&&!LanInvitation.parseAny(invite.encode()).sharedEditor,"client dispatch");
        check(!LanInvitation.parseShared("CVEDIT1|10.0.0.2|27853|").protectedRoom(),"open editor");
        for(String bad:invalid)check(LanInvitation.parseShared(bad.replace("CVLAN1","CVEDIT1"))==null,"reject malformed editor");
        check(LanInvitation.parseAny(null)==null&&LanInvitation.parseShared("CVEDIT2|10.0.0.2|27853|")==null,"reject unknown mode/version");
        System.out.println("LAN invitation validation passed");
    }
}
