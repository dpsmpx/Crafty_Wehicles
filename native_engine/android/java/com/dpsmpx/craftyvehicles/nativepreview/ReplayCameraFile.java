package com.dpsmpx.craftyvehicles.nativepreview;

import java.io.*;
import java.util.zip.CRC32;

// Private versioned sidecar. Stable replay identity is supplied by the
// store; metadata also rejects accidental attachment to a different archive.
final class ReplayCameraFile {
    private static final int MAGIC=0x43564331; // CVC1
    static final int MAX_BYTES=32+64*ReplayCameraPath.MAX_KEYS;
    static byte[] encode(ReplayCameraPath path,long duration,long bytes,int samples)throws IOException{
        if(path==null||duration<0||duration>1800000000L||bytes<12||bytes>ReplayStore.MAX_ARCHIVE||samples<1||samples>36001)
            throw new IOException("Camera metadata");
        ByteArrayOutputStream data=new ByteArrayOutputStream();
        DataOutputStream out=new DataOutputStream(data);
        out.writeInt(MAGIC);out.writeLong(duration);out.writeLong(bytes);out.writeInt(samples);out.writeInt(path.size());
        for(int i=0;i<path.size();i++){
            long time=path.time(i);double[] pose=path.at(time);
            if(time<0||time>duration||!ReplayCameraPath.valid(pose))throw new IOException("Camera key");
            out.writeLong(time);for(double v:pose)out.writeDouble(v);
        }
        out.flush();byte[] payload=data.toByteArray();CRC32 crc=new CRC32();crc.update(payload);
        out.writeInt((int)crc.getValue());out.flush();return data.toByteArray();
    }
    static ReplayCameraPath decode(byte[] data,long duration,long bytes,int samples)throws IOException{
        if(data==null||data.length<32||data.length>MAX_BYTES)throw new IOException("Camera size");
        CRC32 crc=new CRC32();crc.update(data,0,data.length-4);
        DataInputStream in=new DataInputStream(new ByteArrayInputStream(data));
        if(in.readInt()!=MAGIC||in.readLong()!=duration||in.readLong()!=bytes||in.readInt()!=samples)throw new IOException("Camera metadata");
        int count=in.readInt();
        if(count<0||count>ReplayCameraPath.MAX_KEYS||data.length!=32+64*count)throw new IOException("Camera count");
        ReplayCameraPath path=ReplayCameraPath.EMPTY;long previous=-1;
        try{
            for(int i=0;i<count;i++){
                long time=in.readLong();double[] pose=new double[7];
                for(int k=0;k<pose.length;k++)pose[k]=in.readDouble();
                if(time<=previous)throw new IOException("Camera order");
                path=path.put(time,pose,duration);previous=time;
            }
        }catch(IllegalArgumentException ex){throw new IOException("Invalid camera pose",ex);}
        if(in.readInt()!=(int)crc.getValue()||in.read()!=-1)throw new IOException("Camera CRC");
        return path;
    }
}
