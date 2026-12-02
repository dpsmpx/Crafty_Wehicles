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
        System.out.println("Career records and branch progression validated");
    }
}
