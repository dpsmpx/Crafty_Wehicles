package com.dpsmpx.craftyvehicles.nativepreview;

import com.dpsmpx.craftyvehicles.net.LanInvitation;

public final class LanInvitationTest {
    private static void check(boolean ok,String name){if(!ok)throw new AssertionError(name);}
    private static String matrixHash(LanInvitation invite){
        try{
            java.security.MessageDigest digest=java.security.MessageDigest.getInstance("SHA-256");
            boolean[][] qr=invite.qrMatrix();check(qr.length==37,"QR version 5");
            for(boolean[] row:qr){
                check(row.length==37,"QR square");
                for(boolean bit:row)digest.update((byte)(bit?1:0));
            }
            StringBuilder hex=new StringBuilder();for(byte b:digest.digest())hex.append(String.format(java.util.Locale.ROOT,"%02x",b&255));
            return hex.toString();
        }catch(java.security.NoSuchAlgorithmException e){throw new AssertionError(e);}
    }
    private static byte[] bluetoothFrame(LanInvitation invite)throws java.io.IOException{
        java.io.ByteArrayOutputStream out=new java.io.ByteArrayOutputStream();invite.writeBluetooth(out);return out.toByteArray();
    }
    private static boolean rejectsBluetooth(byte[] bytes){
        try{LanInvitation.readBluetooth(new java.io.ByteArrayInputStream(bytes));return false;}
        catch(java.io.IOException expected){return true;}
    }
    private static void bluetoothTests()throws java.io.IOException{
        for(LanInvitation value:new LanInvitation[]{LanInvitation.create("10.0.0.2",27851,""),
            LanInvitation.createShared("192.168.49.1",65535,"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff")}){
            byte[] frame=bluetoothFrame(value);
            check(frame.length==6+value.encode().length(),"bounded Bluetooth frame");
            check(LanInvitation.readBluetooth(new java.io.ByteArrayInputStream(frame)).encode().equals(value.encode()),"Bluetooth round trip");
            check(rejectsBluetooth(java.util.Arrays.copyOf(frame,frame.length-1)),"truncated frame");
            byte[] bad=frame.clone();bad[3]^=1;check(rejectsBluetooth(bad),"unknown frame version");
            bad=frame.clone();bad[4]=1;bad[5]=0;check(rejectsBluetooth(bad),"oversized frame");
            bad=frame.clone();bad[6]=0;check(rejectsBluetooth(bad),"control byte");
            bad=frame.clone();bad[6]='X';check(rejectsBluetooth(bad),"invalid token");
        }
    }
    public static void main(String[] args)throws java.io.IOException{
        bluetoothTests();
        // Independent Python qrcode byte-mode, version 5-L, mask 0 fixtures.
        check(matrixHash(LanInvitation.create("10.0.0.2",27851,"")).equals("d6c8e6ceba4d990db0a56b1e63ce2746c30c4d96a8d50f1a6a1de2bfa8a5b293"),"open game QR");
        check(matrixHash(LanInvitation.createShared("192.168.1.23",27853,"0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef")).equals("6327ccaff66a2f6f091e9e198af9b077298b11a5b9c7b50dc01d52f0d86cabab"),"private editor QR");
        check(matrixHash(LanInvitation.createShared("223.255.255.255",65535,"ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff")).equals("86f9cec95f2fa22d3e8bb3adaebbe5b26f74e0117f5b34dcdedc9b54c1a4e928"),"maximum invitation QR");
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
