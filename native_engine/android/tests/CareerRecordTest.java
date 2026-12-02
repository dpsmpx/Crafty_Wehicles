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
        System.out.println("Career records validated");
    }
}
