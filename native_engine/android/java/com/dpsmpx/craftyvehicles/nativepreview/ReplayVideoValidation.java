package com.dpsmpx.craftyvehicles.nativepreview;

import android.media.MediaExtractor;
import android.media.MediaFormat;
import java.io.File;
import java.io.IOException;
import java.util.concurrent.atomic.AtomicBoolean;

// Validate the completed private container, not just encoder return codes.
// Metadata and sample traversal use the finalized file; no media decoding.
final class ReplayVideoValidation {
    static void check(File file,ReplayVideoPlan plan,AtomicBoolean cancel)throws IOException{
        ReplayVideoExporter.checkCancel(cancel);
        if(!file.isFile()||file.length()<=0||file.length()>ReplayVideoPlan.MAX_FILE)throw new IOException("Video size");
        MediaExtractor extractor=new MediaExtractor();
        try{
            extractor.setDataSource(file.getAbsolutePath());
            int expected=plan.audio?2:1,video=-1,audio=-1;
            if(extractor.getTrackCount()!=expected)throw new IOException("Unexpected video tracks");
            for(int i=0;i<expected;i++){
                MediaFormat format=extractor.getTrackFormat(i);
                String mime=format.getString(MediaFormat.KEY_MIME);
                if(plan.videoMime().equals(mime)&&video<0){
                    if(format.getInteger(MediaFormat.KEY_WIDTH)!=plan.width||format.getInteger(MediaFormat.KEY_HEIGHT)!=plan.height)
                        throw new IOException("Video dimensions");
                    video=i;
                }else if(plan.audio&&plan.audioMime().equals(mime)&&audio<0){
                    if(format.getInteger(MediaFormat.KEY_SAMPLE_RATE)!=ReplayPcm.RATE||
                        format.getInteger(MediaFormat.KEY_CHANNEL_COUNT)!=ReplayPcm.CHANNELS)
                        throw new IOException("Audio format");
                    audio=i;
                }else throw new IOException("Unexpected track codec");
            }
            if(video<0||(plan.audio&&audio<0))throw new IOException("Missing track");
            // Traverse both selected tracks in one pass so switching tracks
            // cannot change the extraction position.
            extractor.selectTrack(video);
            if(audio>=0)extractor.selectTrack(audio);
            int frames=0,packets=0;long firstAudio=-1,lastAudio=-1,lastVideo=-1;
            for(;;){
                ReplayVideoExporter.checkCancel(cancel);
                int track=extractor.getSampleTrackIndex();
                if(track<0)break;
                long pts=extractor.getSampleTime();
                if(track==video){
                    if(pts<=lastVideo||!plan.videoTimestamp(frames,pts))throw new IOException("Video timestamp mismatch");
                    lastVideo=pts;frames++;
                }else if(track==audio){
                    if(pts<0||pts<=lastAudio||++packets>24000)throw new IOException("Audio timestamp mismatch");
                    if(firstAudio<0)firstAudio=pts;
                    lastAudio=pts;
                }else throw new IOException("Unexpected sample track");
                if(!extractor.advance())break;
            }
            if(frames!=plan.frames)throw new IOException("Video frame count mismatch");
            if(plan.audio&&(packets==0||!plan.audioTimestampRange(firstAudio,lastAudio)))throw new IOException("Audio duration mismatch");
        }catch(RuntimeException ex){throw new IOException("Video validation failed",ex);}
        finally{extractor.release();}
    }
}
