package com.dpsmpx.craftyvehicles.nativepreview;

public final class CareerRecordTest {
    private static void check(boolean ok){if(!ok)throw new AssertionError("career record");}
    public static void main(String[] args){
        check(CareerRecord.parse("ENGINEERING\tSUCCESS\t120\t3\t1\t1\t0")!=null);
        check(CareerRecord.parse("FREIGHT\tFAILED\t120\t0\t0\t2\t0")!=null);
        check(CareerRecord.parse("TRAINING\tSUCCESS\t120\t0\t2\t2\t100")!=null);
        check(CareerRecord.parse("LAN\tSUCCESS\t120\t3\t1\t1\t0")==null);
        check(CareerRecord.parse("FREIGHT\tSUCCESS\t120\t0\t1\t1\t0")==null);
        check(CareerRecord.parse("ENGINEERING\tSUCCESS\t120\t3\t0\t1\t0")==null);
        check(CareerRecord.parse("TRAINING\tTIMEOUT\t120\t0\t2\t2\t100")==null);
        check(CareerRecord.parse("TRAINING\tSUCCESS\t-1\t0\t1\t1\t100")==null);
        check(CareerRecord.add(Long.MAX_VALUE-1,2)==Long.MAX_VALUE);
        check(CareerRecord.add(2,3)==5);
        check(CareerProgress.level(-1)==0&&CareerProgress.level(0)==0);
        check(CareerProgress.level(1)==1&&CareerProgress.level(2)==1);
        check(CareerProgress.level(3)==2&&CareerProgress.level(9)==2);
        check(CareerProgress.level(10)==3&&CareerProgress.level(Long.MAX_VALUE)==3);
        check(!CareerProgress.challengeUnlocked(2)&&CareerProgress.challengeUnlocked(3));
        check(CareerProgress.progress(3).contains("10")&&CareerProgress.progress(10).contains("Max"));
        check(CareerProgress.bestTime(0,120,true)==120);
        check(CareerProgress.bestTime(120,60,true)==60);
        check(CareerProgress.bestTime(60,120,true)==60);
        check(CareerProgress.bestTime(60,1,false)==60);
        check(CareerProgress.bestTime(0,0,true)==0&&CareerProgress.bestTime(-1,5,false)==0);
        check(CareerProgress.bestScore(4,8,true)==8&&CareerProgress.bestScore(8,4,true)==8);
        check(CareerProgress.bestScore(8,99,false)==8);
        check(CareerProgress.bestMedal(0,0,0)==0&&CareerProgress.bestMedal(0,0,1)==1);
        check(CareerProgress.bestMedal(0,1,1)==2&&CareerProgress.bestMedal(1,1,1)==3);
        check(CareerProgress.time(0).equals("—")&&CareerProgress.time(121).equals("1.00 s"));
        check(CareerProgress.time(180).equals("1.50 s")&&CareerProgress.time(239).equals("1.99 s"));
        check(CareerProgress.attempts(Long.MAX_VALUE,1,2)==Long.MAX_VALUE);
        String race="race_sprint_0123456789abcdef",custom="custom_0123456789abcdef";
        CareerRecord rr=CareerRecord.parse("RACING\tSUCCESS\t120\t3\t3\t3\t0\t"+race);
        check(rr!=null&&rr.mapId.equals(race));
        check(CareerRecord.parse("ENGINEERING\tSUCCESS\t120\t3\t3\t3\t0\t"+race)==null);
        check(CareerRecord.parse("RACING\tSUCCESS\t120\t3\t3\t3\t0\t"+custom)==null);
        check(CareerRecord.parse("ENGINEERING\tSUCCESS\t120\t3\t3\t3\t0\t../bad")==null);
        check(CareerRecord.parse("ENGINEERING\tSUCCESS\t120\t3\t1\t1\t0\t"+custom)!=null);
        java.util.List<String> index=CareerMapIndex.parse("invalid,RACING:"+race+",RACING:"+race);
        check(index.size()==1&&CareerMapIndex.admit(index,CareerMapIndex.entry(rr))&&index.size()==1);
        check(CareerMapIndex.label(index.get(0)).equals("race_sprint"));
        check(CareerMapIndex.fingerprint(index.get(0)).equals("0123456789abcdef"));
        for(int i=1;i<CareerMapIndex.LIMIT;i++)check(CareerMapIndex.admit(index,"ENGINEERING:custom_"+String.format(java.util.Locale.ROOT,"%016x",i)));
        check(!CareerMapIndex.admit(index,"FREIGHT:"+custom)&&index.size()==CareerMapIndex.LIMIT);
        check(CareerMapIndex.parse(CareerMapIndex.encode(index)).equals(index));
        check(CareerMapIndex.admit(index,CareerMapIndex.entry(rr)));
        String convoy="convoy_recovery_0000000000000001";
        check(CareerRecord.parse("CONVOY\tSUCCESS\t120\t3\t3\t3\t0\t"+convoy)!=null);
        check(CareerRecord.parse("CONVOY\tFAILED\t120\t0\t1\t3\t0\t"+convoy)!=null);
        check(CareerRecord.parse("FREIGHT\tSUCCESS\t120\t3\t3\t3\t0\t"+convoy)==null);
        check(CareerRecord.parse("CONVOY\tSUCCESS\t120\t3\t3\t3\t0\t"+custom)==null);
        check(CareerMapIndex.validEntry("CONVOY:"+convoy)&&!CareerMapIndex.validEntry("FREIGHT:"+convoy));
        String combined="combined_patrol_0123456789abcdef";
        check(CareerRecord.parse("COMBINED\tSUCCESS\t120\t3\t96\t96\t0\t"+combined)!=null);
        check(CareerRecord.parse("COMBINED\tFAILED\t120\t0\t1\t6\t0\t"+custom)!=null);
        check(CareerRecord.parse("COMBINED\tSUCCESS\t120\t3\t97\t97\t0\t"+combined)==null);
        check(CareerRecord.parse("TRAINING\tSUCCESS\t120\t0\t3\t3\t100\t"+combined)==null);
        check(CareerRecord.parse("COMBINED\tSUCCESS\t120\t3\t3\t3\t0\t"+race)==null);
        check(CareerMapIndex.validEntry("COMBINED:"+combined)&&!CareerMapIndex.validEntry("FREIGHT:"+combined));
        check(CareerRecord.parse("COMBINED\tTIMEOUT\t120\t0\t0\t5\t0\tcombat_patrol_0000000000000001")!=null);
        check(CareerMapIndex.validEntry("COMBINED:combat_freight_0000000000000001"));
        check(!CareerMapIndex.validEntry("FREIGHT:combat_freight_0000000000000001"));
        check(CareerMapIndex.validEntry("CONVOY:convoy_maintenance_0000000000000001"));
        check(CareerRecord.parse("CONVOY\tSUCCESS\t120\t3\t3\t3\t0\tconvoy_maintenance_0000000000000001")!=null);
        System.out.println("Career records and branch progression validated");
    }
}
