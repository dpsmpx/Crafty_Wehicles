package com.dpsmpx.craftyvehicles.nativepreview;
public final class ModelReviewTest {
    private static void check(boolean b){if(!b)throw new AssertionError();}
    public static void main(String[] args){
        PartCatalog catalog=PartCatalog.parse("block\tBlock\tStructure and cab\t1x1x1\t1\nwheel\tWheel\tDrive and wheels\t1x1x1\t1\nbeam\tBeam\tStructure and cab\t1x1x1\t1\n");
        ModelReview j=new ModelReview();
        check(j.put(new ModelReview.Entry("block","build A",true,true,23,50,-1,1,"ok")));
        check(j.put(new ModelReview.Entry("wheel","build A",true,false,0,100,50,2,"missing\tpart\nline")));
        check(j.put(new ModelReview.Entry("beam","build B",false,true,0,100,0,1,"")));
        check(!j.put(new ModelReview.Entry("block","build A",true,true,24,100,0,1,"")));
        check(!j.put(new ModelReview.Entry("block","build A",true,true,0,100,0,2," ")));
        check(!j.put(new ModelReview.Entry("bad\tID","build A",true,true,0,100,0,1,"")));
        check(j.get("wheel").note.equals("missing part line"));
        ModelReview parsed=ModelReview.parse(j.encode());
        check(parsed.encode().equals(j.encode()));
        check(java.util.Arrays.equals(parsed.counts(catalog,"build A"),new int[]{1,1,0,1}));
        check(java.util.Arrays.equals(parsed.counts(catalog,"build B"),new int[]{0,0,0,3}));
        check(parsed.report(catalog,"build A").contains("total=3 pass=1 issue=1 unreviewed=0 stale_or_legacy=1"));
        parsed.remove("wheel");check(parsed.report(catalog,"build A").contains("wheel\t-\t-\t-\t-\t-\t-\tunreviewed"));
        check(ModelReview.parse("bad").get("block")==null);
        check(ModelReview.parse(j.encode()+"block\tbad\t1\t1\t0\t100\t0\tpass\t\n").get("block").build.equals("build A"));
        check(ModelReview.clean(new String(new char[600]).replace('\0','x'),512).length()==512);
        ModelReview bounded=new ModelReview();
        for(int i=0;i<ModelReview.LIMIT;i++)check(bounded.put(new ModelReview.Entry("p"+i,"build A",true,true,0,100,0,1,"")));
        check(!bounded.put(new ModelReview.Entry("extra","build A",true,true,0,100,0,1,"")));
        check(bounded.put(new ModelReview.Entry("p0","build B",true,true,0,100,0,1,"")));
        System.out.println("model review checks passed");
    }
}
