package com.dpsmpx.craftyvehicles.net;

import java.util.Locale;

// Strict, bounded plain-text v1 invitation. No URL handlers, DNS, auto-connect,
// code execution or storage. Explicit confirmation belongs to the Activity.
public final class LanInvitation {
    public static final int MAX_LENGTH=128;
    public final String address,code;
    public final int port;
    public final boolean sharedEditor;
    private LanInvitation(String address,int port,String code,boolean sharedEditor){
        this.address=address;this.port=port;this.code=code;this.sharedEditor=sharedEditor;
    }
    public static boolean usableAddress(String ip){
        if(ip==null||ip.length()<7||ip.length()>15)return false;
        String[] parts=ip.split("\\.",-1);
        if(parts.length!=4)return false;
        int first=-1;
        for(int i=0;i<4;i++){
            String p=parts[i];
            if(p.isEmpty()||p.length()>3||(p.length()>1&&p.charAt(0)=='0'))return false;
            int n=0;
            for(int j=0;j<p.length();j++){char ch=p.charAt(j);if(ch<'0'||ch>'9')return false;n=n*10+ch-'0';}
            if(n>255)return false;
            if(i==0)first=n;
        }
        // Invitations are for another device, never loopback, unspecified or multicast.
        return first>0&&first!=127&&first<224;
    }
    public static LanInvitation create(String address,int port,String code){return create(address,port,code,false);}
    public static LanInvitation createShared(String address,int port,String code){return create(address,port,code,true);}
    private static LanInvitation create(String address,int port,String code,boolean sharedEditor){
        if(!usableAddress(address)||port<1024||port>65535||code==null||(!code.isEmpty()&&!code.matches("[0-9a-fA-F]{64}")))return null;
        return new LanInvitation(address,port,code.toLowerCase(Locale.ROOT),sharedEditor);
    }
    // Existing gameplay-only parser remains strict for server-side callers.
    public static LanInvitation parse(String raw){return parseKind(raw,false);}
    public static LanInvitation parseShared(String raw){return parseKind(raw,true);}
    public static LanInvitation parseAny(String raw){
        LanInvitation game=parse(raw);return game!=null?game:parseShared(raw);
    }
    private static LanInvitation parseKind(String raw,boolean sharedEditor){
        if(raw==null||raw.length()>MAX_LENGTH)return null;
        String[] fields=raw.trim().split("\\|",-1);
        if(fields.length!=4||!fields[0].equals(sharedEditor?"CVEDIT1":"CVLAN1")||!fields[2].matches("[1-9][0-9]{3,4}"))return null;
        return create(fields[1],Integer.parseInt(fields[2]),fields[3],sharedEditor);
    }
    // Never use DNS or public IP lookup. Let the user choose the reachable interface.
    public static String[] localAddresses(){
        java.util.TreeSet<String> addresses=new java.util.TreeSet<>();
        try{
            java.util.Enumeration<java.net.NetworkInterface> interfaces=java.net.NetworkInterface.getNetworkInterfaces();
            while(interfaces!=null&&interfaces.hasMoreElements()){
                java.net.NetworkInterface network=interfaces.nextElement();
                if(!network.isUp()||network.isLoopback())continue;
                java.util.Enumeration<java.net.InetAddress> ips=network.getInetAddresses();
                while(ips.hasMoreElements()){
                    java.net.InetAddress ip=ips.nextElement();
                    if(ip instanceof java.net.Inet4Address&&usableAddress(ip.getHostAddress()))addresses.add(ip.getHostAddress());
                }
            }
        }catch(java.net.SocketException|SecurityException e){addresses.clear();}
        return addresses.toArray(new String[0]);
    }
    // QR Model 2, version 5-L, byte mode, mask 0. All canonical invitation
    // strings fit its 106-byte capacity. No network, files, Android or external
    // dependency. A fresh row-major matrix is returned only on explicit request.
    public boolean[][] qrMatrix(){
        final byte[] bytes=encode().getBytes(java.nio.charset.StandardCharsets.US_ASCII);
        if(bytes.length>106)throw new IllegalStateException("Invitation exceeds QR capacity");
        final int[] words=new int[134];
        int bit=0;
        bit=appendBits(words,bit,4,4);
        bit=appendBits(words,bit,bytes.length,8);
        for(byte b:bytes)bit=appendBits(words,bit,b&255,8);
        bit+=Math.min(4,108*8-bit);
        int used=(bit+7)/8;
        for(int i=used;i<108;i++)words[i]=(i-used)%2==0?0xec:0x11;
        // Version 5-L has one RS block: 108 data and 26 parity codewords.
        int[] generator=new int[27];generator[0]=1;
        int root=1;
        for(int degree=0;degree<26;degree++){
            for(int j=degree+1;j>0;j--)generator[j]^=qrMultiply(generator[j-1],root);
            root=qrMultiply(root,2);
        }
        int[] remainder=words.clone();
        for(int i=0;i<108;i++){
            int factor=remainder[i];
            for(int j=0;j<=26;j++)remainder[i+j]^=qrMultiply(generator[j],factor);
        }
        System.arraycopy(remainder,108,words,108,26);
        final int size=37;
        boolean[][] dark=new boolean[size][size],reserved=new boolean[size][size];
        for(int i=0;i<size;i++){
            qrSet(dark,reserved,6,i,i%2==0);
            qrSet(dark,reserved,i,6,i%2==0);
        }
        qrFinder(dark,reserved,3,3);
        qrFinder(dark,reserved,size-4,3);
        qrFinder(dark,reserved,3,size-4);
        for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++)
            qrSet(dark,reserved,30+dx,30+dy,Math.max(Math.abs(dx),Math.abs(dy))!=1);
        // BCH format word for error-correction L and mask 0, including XOR mask.
        int format=0x77c4;
        for(int i=0;i<6;i++)qrSet(dark,reserved,8,i,((format>>>i)&1)!=0);
        qrSet(dark,reserved,8,7,((format>>>6)&1)!=0);
        qrSet(dark,reserved,8,8,((format>>>7)&1)!=0);
        qrSet(dark,reserved,7,8,((format>>>8)&1)!=0);
        for(int i=9;i<15;i++)qrSet(dark,reserved,14-i,8,((format>>>i)&1)!=0);
        for(int i=0;i<8;i++)qrSet(dark,reserved,size-1-i,8,((format>>>i)&1)!=0);
        for(int i=8;i<15;i++)qrSet(dark,reserved,8,size-15+i,((format>>>i)&1)!=0);
        qrSet(dark,reserved,8,size-8,true);
        int cursor=0;
        for(int right=size-1;right>=1;right-=2){
            if(right==6)right=5;
            boolean up=((right+1)&2)==0;
            for(int step=0;step<size;step++){
                int y=up?size-1-step:step;
                for(int x=right;x>=right-1;x--){
                    if(reserved[y][x])continue;
                    boolean value=cursor<words.length*8&&((words[cursor/8]>>>(7-cursor%8))&1)!=0;
                    dark[y][x]=value^((x+y)%2==0);cursor++;
                }
            }
        }
        if(cursor!=words.length*8+7)throw new IllegalStateException("QR layout");
        return dark;
    }
    private static int appendBits(int[] words,int pos,int value,int count){
        for(int i=count-1;i>=0;i--,pos++)words[pos/8]|=((value>>>i)&1)<<(7-pos%8);
        return pos;
    }
    private static int qrMultiply(int a,int b){
        int result=0;
        while(b!=0){
            if((b&1)!=0)result^=a;
            b>>>=1;a<<=1;if((a&256)!=0)a^=0x11d;
        }
        return result;
    }
    private static void qrSet(boolean[][] dark,boolean[][] reserved,int x,int y,boolean value){
        if(x<0||y<0||x>=dark.length||y>=dark.length)return;
        dark[y][x]=value;reserved[y][x]=true;
    }
    private static void qrFinder(boolean[][] dark,boolean[][] reserved,int x,int y){
        for(int dy=-4;dy<=4;dy++)for(int dx=-4;dx<=4;dx++){
            int d=Math.max(Math.abs(dx),Math.abs(dy));
            qrSet(dark,reserved,x+dx,y+dy,d!=2&&d!=4);
        }
    }
    // One bounded binary invitation frame for an explicitly selected bonded
    // Bluetooth peer. The receiving Activity still requires reviewed admission.
    private static final int BLUETOOTH_MAGIC=0x43564231; // CVB1
    public void writeBluetooth(java.io.OutputStream stream)throws java.io.IOException{
        byte[] bytes=encode().getBytes(java.nio.charset.StandardCharsets.US_ASCII);
        java.io.DataOutputStream out=new java.io.DataOutputStream(stream);
        out.writeInt(BLUETOOTH_MAGIC);out.writeShort(bytes.length);out.write(bytes);out.flush();
    }
    public static LanInvitation readBluetooth(java.io.InputStream stream)throws java.io.IOException{
        java.io.DataInputStream in=new java.io.DataInputStream(stream);
        if(in.readInt()!=BLUETOOTH_MAGIC)throw new java.io.IOException("Invitation version");
        int length=in.readUnsignedShort();
        if(length<1||length>MAX_LENGTH)throw new java.io.IOException("Invitation size");
        byte[] bytes=new byte[length];in.readFully(bytes);
        for(byte b:bytes)if(b<32||b>126)throw new java.io.IOException("Invitation encoding");
        String raw=new String(bytes,java.nio.charset.StandardCharsets.US_ASCII);
        LanInvitation invite=parseAny(raw);
        if(invite==null||!invite.encode().equals(raw))throw new java.io.IOException("Invitation format");
        return invite;
    }
    public String encode(){return (sharedEditor?"CVEDIT1|":"CVLAN1|")+address+"|"+port+"|"+code;}
    public String endpoint(){return address+":"+port;}
    public boolean protectedRoom(){return !code.isEmpty();}
}
