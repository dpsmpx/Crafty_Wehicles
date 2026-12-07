package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class RunResultTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        RunResult a=RunResult.single("RUN_RESULT1\n1\tMATCH\tWIN\t120\t1\t1\t0");
        check(a!=null&&a.id==1&&a.kind.equals("MATCH"),"manual envelope");
        String mission="2\tOBJECTIVE\tENGINEERING\tSUCCESS\t120\t3\t1\t1\t0";
        List<RunResult> batch=RunResult.batch("RUN_RESULTS1\n1\tMATCH\tWIN\t120\t1\t1\t0\n"+mission+"\n3\tLESSON\tdrive\n");
        check(batch.size()==3&&batch.get(2).id==3,"ordered auto events");
        check(RunResult.batch("RUN_RESULTS1\n"+mission+"\n1\tLESSON\tdrive\n").size()==1,"stop on out-of-order");
        check(RunResult.batch("RUN_RESULTS1\n1\tMATCH\trunning\t0\t0\t0\t0\n"+mission).isEmpty(),"no acknowledge past invalid result");
        check(RunResult.single("RUN_RESULT1\n0\tLESSON\tdrive")==null&&RunResult.single("RUN_RESULT1\n1\tLESSON\tother")==null,"reject invalid IDs and lesson");
        check(RunResult.single("RUN_RESULT1\n4\tLESSON\treverse")!=null&&
              RunResult.single("RUN_RESULT1\n5\tLESSON\tsteering")!=null,"new lesson receipts");
        check(RunResult.batch("RUN_RESULTS1\n4\tLESSON\treverse\n5\tLESSON\tbad\n6\tLESSON\tsteering\n").size()==1,"invalid lesson stops acknowledgement");
        String race="4\tMATCH\tRACE1\tsprint\tWIN\t840\t3\t2\t840\t0";
        check(RunResult.single("RUN_RESULT1\n"+race)!=null,"versioned racing result in existing mailbox");
        check(RunResult.batch("RUN_RESULTS1\n"+race+"\n5\tMATCH\tRACE1\tslalom\tWIN\t100\t5\t2\t0\t0\n6\tLESSON\tdrive\n").size()==1,"invalid race stops acknowledgement");
        String prefix="0123456789abcdef0123456789abcdef:",id=prefix+"1";
        String receipts=CareerReceipts.append("",id);
        check(CareerReceipts.contains(receipts,id)&&CareerReceipts.append(receipts,id).equals(receipts),"idempotent receipt");
        check(!CareerReceipts.contains(receipts,prefix+"2"),"same value in new run remains distinct");
        for(int i=2;i<=300;i++)receipts=CareerReceipts.append(receipts,prefix+i);
        check(CareerReceipts.parse(receipts).size()==CareerReceipts.LIMIT&&CareerReceipts.contains(receipts,prefix+"300")&&!CareerReceipts.contains(receipts,id),"bounded receipts");
        check(CareerReceipts.parse("bad,"+prefix+"2,"+prefix+"2").size()==1,"validate saved receipts");
        System.out.println("Run result envelopes and idempotent career receipts passed");
    }
}
