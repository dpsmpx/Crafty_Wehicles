package com.dpsmpx.craftyvehicles.nativepreview;
import java.io.*;
import java.nio.file.Files;
import java.util.*;
import java.util.zip.CRC32;
public final class ReplayStoreTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    static void u32(byte[] b,int at,long v){for(int i=0;i<4;i++)b[at+i]=(byte)(v>>(i*8));}
    public static void main(String[] args)throws Exception{
        byte[] bytes=new byte[24];u32(bytes,0,0x31505243L);u32(bytes,4,1);
        CRC32 crc=new CRC32();crc.update(bytes,0,bytes.length-4);u32(bytes,bytes.length-4,crc.getValue());
        check(ReplayStore.validArchive(bytes,1)&&!ReplayStore.validArchive(bytes,2),"CRC and header");
        check(!ReplayStore.hasTerrain(bytes),"legacy archive has no terrain");
        byte[] v2=new byte[48];u32(v2,0,0x32505243L);u32(v2,4,1);u32(v2,8,8);
        System.arraycopy(bytes,0,v2,20,bytes.length);CRC32 outer=new CRC32();outer.update(v2,0,v2.length-4);u32(v2,v2.length-4,outer.getValue());
        check(ReplayStore.hasTerrain(v2)&&ReplayStore.validArchive(v2,1),"v2 outer metadata and CRC");
        v2[13]^=1;check(!ReplayStore.validArchive(v2,1),"v2 damage rejected");
        ReplayStatus a=ReplayStatus.parse("REPLAY1\tREADY\t1\t1\t50000\t24\t0\t1"),b=ReplayStatus.parse("REPLAY1\tLIMIT\t2\t1\t50000\t24\t0\t0"),c=ReplayStatus.parse("REPLAY1\tREADY\t3\t1\t50000\t24\t0\t0");
        check(a!=null&&a.pending()&&b!=null&&b.pending()&&c!=null,"status");
        check(ReplayStatus.parse("REPLAY1\tREADY\t1\t0\t0\t12\t0\t1")==null,"reject empty archive");
        File dir=Files.createTempDirectory("cv-replay").toFile();
        try{
            ReplayStore store=new ReplayStore(dir);String uuid="0123456789abcdef0123456789abcdef";
            check(store.save(uuid,a,bytes,1)==null&&store.save(uuid,a,bytes,1)==null&&store.entries().size()==1,"idempotent commit");
            check(Arrays.equals(store.read(uuid+"_1"),bytes)&&store.read("missing")==null,"bounded playback read");
            double[] pose={0,2,0,0.7,0.4,10,1};
            ReplayCameraPath path=ReplayCameraPath.EMPTY.put(0,pose,50000).put(50000,new double[]{2,2,0,1,0.4,12,1},50000);
            check(store.saveCamera(uuid+"_1",path),"save camera path");
            check(new ReplayStore(dir).readCamera(uuid+"_1").size()==2,"persistent reload");
            check(store.readCamera(uuid+"_1").at(25000)[0]==1,"interpolation preserved");
            check(!store.saveCamera("../bad",path)&&!store.saveCamera(uuid+"_99",path),"reject missing or unsafe ID");
            check(store.favorite(uuid+"_1",true),"favorite");
            check(store.readCamera(uuid+"_1").size()==2,"favorite retains camera path");
            check(store.saveCamera(uuid+"_1",path.remove(0))&&store.readCamera(uuid+"_1").size()==1,"atomic replacement");
            check(store.saveCamera(uuid+"_1",path),"restore two keys");
            File sidecar=new File(dir,uuid+"_1.cvc");
            byte[] original=Files.readAllBytes(sidecar.toPath());byte[] damaged=original.clone();damaged[35]^=1;
            Files.write(sidecar.toPath(),damaged);
            boolean bad=false;try{store.readCamera(uuid+"_1");}catch(IOException ex){bad=true;}
            check(bad&&Arrays.equals(store.read(uuid+"_1"),bytes),"bad sidecar leaves replay intact");
            Files.write(sidecar.toPath(),original);
            check(store.saveCamera(uuid+"_1",ReplayCameraPath.EMPTY)&&!sidecar.exists()&&store.readCamera(uuid+"_1").size()==0,"clear persisted");
            check(store.saveCamera(uuid+"_1",path),"favorite path restored");
            byte[] encoded=ReplayCameraFile.encode(path,50000,24,1);
            check(encoded.length==160&&ReplayCameraFile.decode(encoded,50000,24,1).size()==2,"CVC1 exact size");
            bad=false;try{ReplayCameraFile.decode(encoded,50001,24,1);}catch(IOException ex){bad=true;}
            check(bad,"metadata mismatch");
            check(store.save(uuid,b,bytes,1)==null&&store.saveCamera(uuid+"_2",path),"ordinary path");
            check(store.save(uuid,c,bytes,1)==null&&!new File(dir,uuid+"_2.cvc").exists(),"eviction cleans camera path");
            check(store.saveCamera(uuid+"_3",path),"new ordinary path");
            List<ReplayStore.Entry> rows=store.entries();
            check(rows.size()==2&&ReplayStore.total(rows)==48,"retain favorite plus latest ordinary");
            check(rows.stream().anyMatch(x->x.favorite&&x.id.equals(uuid+"_1"))&&rows.stream().anyMatch(x->x.id.equals(uuid+"_3")),"protected favorite");
            check(store.importValidated(a,bytes,1)!=null&&store.entries().size()==2,"full import never evicts");
            check(store.importValidated(a,bytes,2)==null&&store.entries().size()==3,"import creates independent local ID");
            List<ReplayStore.Entry> imported=store.entries();
            check(imported.stream().anyMatch(x->!x.id.startsWith(uuid)&&Arrays.equals(store.read(x.id),bytes)),"import bytes preserved");
            check(imported.stream().anyMatch(x->x.favorite&&x.id.equals(uuid+"_1")),"import protects favorites");
            ReplayLibraryModel model=new ReplayLibraryModel(imported,Locale.US,TimeZone.getTimeZone("UTC"));
            check(model.count==3&&model.totalBytes==72,"presentation count and total");
            check(model.group(true).size()==1&&model.group(true).get(0).id.equals(uuid+"_1"),"favorite group");
            ArrayList<ReplayStore.Entry> ordinary=new ArrayList<>();
            for(ReplayStore.Entry entry:imported)if(!entry.favorite)ordinary.add(entry);
            check(model.group(false).equals(ordinary),"stable recent order");
            java.text.SimpleDateFormat expectedDate=new java.text.SimpleDateFormat("yyyy-MM-dd HH:mm",Locale.US);
            expectedDate.setTimeZone(TimeZone.getTimeZone("UTC"));
            ReplayStore.Entry row=ordinary.get(0);
            check(model.metadata(row).equals(expectedDate.format(new Date(row.modified))+" · 0:00 · 24 B"),"metadata parity");
            check(ReplayLibraryModel.size(1023).equals("1023 B")&&ReplayLibraryModel.size(1024).equals("1.0 KiB")&&
                ReplayLibraryModel.size(1048576).equals("1.0 MiB"),"size unit boundaries");
            imported.clear();
            check(model.count==3&&model.group(false).size()==2,"snapshot isolated from caller");
            boolean immutable=false;try{model.group(true).clear();}catch(UnsupportedOperationException ex){immutable=true;}
            check(immutable,"immutable group");
            ReplayLibraryModel empty=new ReplayLibraryModel(Collections.emptyList(),Locale.US,TimeZone.getTimeZone("UTC"));
            check(empty.count==0&&empty.totalBytes==0&&empty.group(true).isEmpty()&&empty.group(false).isEmpty(),"empty presentation");
            check(store.read(null)==null&&!store.hasRecording(null)&&!store.favorite(null,true)&&!store.remove(null),"null ID rejected");
            check(Arrays.equals(ReplayStore.readDocument(new ByteArrayInputStream(bytes)),bytes),"document bytes");
            InputStream oversize=new InputStream(){
                int remaining=ReplayStore.MAX_ARCHIVE+1;
                public int read(){return remaining-->0?0:-1;}
                public int read(byte[] out,int off,int len){if(remaining<=0)return -1;int n=Math.min(len,remaining);remaining-=n;return n;}
            };
            boolean refused=false;try{ReplayStore.readDocument(oversize);}catch(IOException ex){refused=true;}
            check(refused,"bounded external stream");
            File pending=new File(dir,"r_"+uuid+"_4_50000_1_0_m.crp.part");
            Files.write(pending.toPath(),bytes);
            ReplayStore.Recovery full=store.recoverCompleted(2,data->a);
            check(full.restored==0&&full.retained==1&&pending.exists(),"recovery no eviction at limit");
            ReplayStore.Recovery wrong=store.recoverCompleted(3,data->ReplayStatus.parse("REPLAY1\\tREADY\\t1\\t1\\t0\\t24\\t0\\t0".replace("\\t","\t")));
            check(wrong.retained==1&&pending.exists(),"recovery metadata mismatch");
            ReplayStore.Recovery recovered=store.recoverCompleted(3,data->a);
            check(recovered.restored==1&&!pending.exists()&&Arrays.equals(store.read(uuid+"_4"),bytes),"completed temp recovered");
            Files.write(pending.toPath(),bytes);
            check(store.recoverCompleted(3,data->a).duplicates==1&&!pending.exists(),"same archive duplicate cleanup");
            File partial=new File(dir,"r_"+uuid+"_5_50000_1_0_m.crp.part");Files.write(partial.toPath(),new byte[]{1,2,3});
            check(store.recoverCompleted(4,data->a).retained==1&&partial.exists(),"partial retained");
            File cache=Files.createTempDirectory("cv-replay-share").toFile();
            try{
                long now=System.currentTimeMillis();
                String token=ReplayStore.stageShare(cache,bytes,now);
                File copy=ReplayStore.sharedFile(cache,token,now);
                check(copy!=null&&Arrays.equals(Files.readAllBytes(copy.toPath()),bytes),"immutable share");
                check(ReplayStore.sharedFile(cache,"../"+token,now)==null&&ReplayStore.sharedFile(cache,token,now+ReplayStore.SHARE_TTL)==null,"path and expiry");
                for(int i=1;i<ReplayStore.SHARE_LIMIT;i++)ReplayStore.stageShare(cache,bytes,now);
                boolean fullCache=false;try{ReplayStore.stageShare(cache,bytes,now);}catch(IOException ex){fullCache=true;}
                check(fullCache&&copy.exists(),"unexpired shares not evicted");
                String fresh=ReplayStore.stageShare(cache,bytes,now+ReplayStore.SHARE_TTL);
                check(!copy.exists()&&ReplayStore.sharedFile(cache,fresh,now+ReplayStore.SHARE_TTL)!=null,"expired share cleanup");
            }finally{for(File f:cache.listFiles())f.delete();cache.delete();}
            check(store.readCamera(uuid+"_1").size()==2,"favorite sidecar still present");
            check(store.remove(uuid+"_3")&&!new File(dir,uuid+"_3.cvc").exists(),"explicit delete cleans sidecar");
            check(store.save(uuid,c,bytes,4)==null&&store.readCamera(uuid+"_3").size()==0,"new archive has no orphan path");
            File orphan=new File(dir,uuid+"_99.cvc");Files.write(orphan.toPath(),original);store.entries();
            check(!orphan.exists(),"orphan cleanup");
            File orphanPart=new File(dir,uuid+"_99.cvc.part");Files.write(orphanPart.toPath(),original);store.entries();
            check(!orphanPart.exists()&&sidecar.exists(),"orphan part cleanup preserves live camera");
            bytes[10]^=1;check(store.importValidated(a,bytes,4)!=null&&store.entries().size()==4,"damaged import without eviction");
            check(store.save(uuid,b,bytes,1)!=null&&store.entries().size()==4,"reject damaged archive without eviction");
        }finally{for(File file:dir.listFiles())file.delete();dir.delete();}
        System.out.println("Replay local store and retention passed");
    }
}
