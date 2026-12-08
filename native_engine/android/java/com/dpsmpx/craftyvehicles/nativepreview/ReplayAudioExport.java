package com.dpsmpx.craftyvehicles.nativepreview;

import android.media.*;
import android.os.SystemClock;
import java.io.*;
import java.nio.ByteBuffer;
import java.util.concurrent.atomic.AtomicBoolean;

// Sequential audio encode and remux. No concurrent video/audio codec
// requirement; bounded buffers, no full PCM allocation or re-encoding video.
final class ReplayAudioExport {
    private static final String MIME="audio/mp4a-latm";
    private static final long AUDIO_LIMIT=8L*1024*1024;
    private static String encoder(){
        for(MediaCodecInfo info:new MediaCodecList(MediaCodecList.REGULAR_CODECS).getCodecInfos()){
            if(!info.isEncoder())continue;
            try{
                MediaCodecInfo.CodecCapabilities caps=info.getCapabilitiesForType(MIME);
                MediaCodecInfo.AudioCapabilities audio=caps.getAudioCapabilities();
                if(audio!=null&&audio.isSampleRateSupported(ReplayPcm.RATE)&&audio.getMaxInputChannelCount()>=ReplayPcm.CHANNELS&&audio.getBitrateRange().contains(ReplayPcm.BITRATE)){
                    for(MediaCodecInfo.CodecProfileLevel p:caps.profileLevels)if(p.profile==MediaCodecInfo.CodecProfileLevel.AACObjectLC)return info.getName();
                }
            }catch(RuntimeException ignored){}
        }
        return null;
    }
    static void encode(long[] track,ReplayVideoPlan plan,File file,AtomicBoolean cancel)throws IOException{
        String name=encoder();if(name==null)throw new IOException("AAC encoder unavailable");
        ReplayPcm pcm=new ReplayPcm(track,plan.start,plan.end);
        MediaCodec codec=null;MediaMuxer mux=null;boolean running=false,muxStarted=false;
        try{
            codec=MediaCodec.createByCodecName(name);
            MediaFormat format=MediaFormat.createAudioFormat(MIME,ReplayPcm.RATE,ReplayPcm.CHANNELS);
            format.setInteger(MediaFormat.KEY_AAC_PROFILE,MediaCodecInfo.CodecProfileLevel.AACObjectLC);
            format.setInteger(MediaFormat.KEY_BIT_RATE,ReplayPcm.BITRATE);
            format.setInteger(MediaFormat.KEY_MAX_INPUT_SIZE,4096);
            codec.configure(format,null,null,MediaCodec.CONFIGURE_FLAG_ENCODE);codec.start();running=true;
            mux=new MediaMuxer(file.getAbsolutePath(),MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
            MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();
            int audioTrack=-1,samples=0;boolean inputDone=false,outputDone=false;
            long previous=-1,bytes=0,deadline=SystemClock.elapsedRealtime()+15000;
            while(!outputDone){
                ReplayVideoExporter.checkCancel(cancel);
                boolean advanced=false;
                if(!inputDone){
                    int index=codec.dequeueInputBuffer(1000);
                    if(index>=0){
                        ByteBuffer buffer=codec.getInputBuffer(index);if(buffer==null)throw new IOException("AAC input");
                        buffer.clear();long pts=pcm.pts();
                        if(pcm.position()==pcm.frames()){
                            codec.queueInputBuffer(index,0,0,pts,MediaCodec.BUFFER_FLAG_END_OF_STREAM);inputDone=true;
                        }else{
                            int n=pcm.write(buffer,1024);if(n==0)throw new IOException("AAC input capacity");
                            codec.queueInputBuffer(index,0,n*4,pts,0);
                        }
                        advanced=true;
                    }
                }
                int index=codec.dequeueOutputBuffer(info,1000);
                if(index==MediaCodec.INFO_OUTPUT_FORMAT_CHANGED){
                    if(muxStarted)throw new IOException("Repeated AAC format");
                    audioTrack=mux.addTrack(codec.getOutputFormat());mux.start();muxStarted=true;advanced=true;
                }else if(index>=0){
                    try{
                        if((info.flags&MediaCodec.BUFFER_FLAG_CODEC_CONFIG)==0&&info.size>0){
                            ByteBuffer buffer=codec.getOutputBuffer(index);
                            if(buffer==null||!muxStarted||info.presentationTimeUs<0||info.presentationTimeUs<=previous)throw new IOException("AAC timestamp");
                            bytes+=info.size;if(bytes>AUDIO_LIMIT||file.length()>AUDIO_LIMIT)throw new IOException("AAC quota");
                            buffer.position(info.offset);buffer.limit(info.offset+info.size);
                            mux.writeSampleData(audioTrack,buffer,info);previous=info.presentationTimeUs;samples++;
                        }
                        outputDone=(info.flags&MediaCodec.BUFFER_FLAG_END_OF_STREAM)!=0;
                    }finally{codec.releaseOutputBuffer(index,false);}
                    advanced=true;
                }
                if(advanced)deadline=SystemClock.elapsedRealtime()+15000;
                else if(SystemClock.elapsedRealtime()>deadline)throw new IOException("AAC timeout");
            }
            if(!inputDone||!muxStarted||samples==0)throw new IOException("Incomplete AAC");
            mux.stop();muxStarted=false;
            if(file.length()<=0||file.length()>AUDIO_LIMIT)throw new IOException("AAC size");
        }finally{
            if(codec!=null){if(running)try{codec.stop();}catch(RuntimeException ignored){}try{codec.release();}catch(RuntimeException ignored){}}
            if(mux!=null)try{mux.release();}catch(RuntimeException ignored){}
        }
    }
    private static int track(MediaExtractor extractor,String mime)throws IOException{
        for(int i=0;i<extractor.getTrackCount();i++){
            if(mime.equals(extractor.getTrackFormat(i).getString(MediaFormat.KEY_MIME))){extractor.selectTrack(i);return i;}
        }
        throw new IOException("Track missing");
    }
    static void combine(File video,File audio,File output,String videoMime,AtomicBoolean cancel)throws IOException{
        if(!"video/avc".equals(videoMime)&&!"video/hevc".equals(videoMime))throw new IOException("Unsupported MP4 video track");
        if(video.length()+audio.length()>ReplayVideoPlan.MAX_FILE)throw new IOException("Video quota");
        MediaExtractor v=new MediaExtractor(),a=new MediaExtractor();MediaMuxer mux=null;
        try{
            v.setDataSource(video.getAbsolutePath());a.setDataSource(audio.getAbsolutePath());
            int vi=track(v,videoMime),ai=track(a,MIME);
            mux=new MediaMuxer(output.getAbsolutePath(),MediaMuxer.OutputFormat.MUXER_OUTPUT_MPEG_4);
            int vt=mux.addTrack(v.getTrackFormat(vi)),at=mux.addTrack(a.getTrackFormat(ai));mux.start();
            ByteBuffer data=ByteBuffer.allocateDirect(8*1024*1024);
            MediaCodec.BufferInfo info=new MediaCodec.BufferInfo();
            long lastV=-1,lastA=-1,bytes=0;
            while(v.getSampleTime()>=0||a.getSampleTime()>=0){
                ReplayVideoExporter.checkCancel(cancel);
                long vp=v.getSampleTime(),ap=a.getSampleTime();
                boolean useVideo=vp>=0&&(ap<0||vp<=ap);
                MediaExtractor source=useVideo?v:a;long pts=source.getSampleTime();
                int flags=source.getSampleFlags();
                if((flags&~MediaExtractor.SAMPLE_FLAG_SYNC)!=0||pts<=(useVideo?lastV:lastA))throw new IOException("Invalid mux sample");
                data.clear();int n=source.readSampleData(data,0);
                if(n<=0||n>data.capacity())throw new IOException("Mux sample size");
                bytes+=n;if(bytes>ReplayVideoPlan.MAX_FILE||output.length()>ReplayVideoPlan.MAX_FILE)throw new IOException("Mux quota");
                data.position(0);data.limit(n);info.set(0,n,pts,flags);
                mux.writeSampleData(useVideo?vt:at,data,info);
                if(useVideo)lastV=pts;else lastA=pts;
                source.advance();
            }
            if(lastV<0||lastA<0)throw new IOException("Incomplete tracks");
            mux.stop();
            if(output.length()<=0||output.length()>ReplayVideoPlan.MAX_FILE)throw new IOException("MP4 size");
            try(RandomAccessFile saved=new RandomAccessFile(output,"rw")){saved.getFD().sync();}
        }finally{
            v.release();a.release();if(mux!=null)try{mux.release();}catch(RuntimeException ignored){}
        }
    }
}
