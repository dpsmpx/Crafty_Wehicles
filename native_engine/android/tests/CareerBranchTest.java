package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class CareerBranchTest {
    static void check(boolean b,String label){if(!b)throw new AssertionError(label);}
    public static void main(String[] args){
        Map<String,Long> values=new HashMap<>();
        values.put("result_WIN",3L);values.put("result_LOSS",2L);values.put("result_DRAW",1L);values.put("combat_best_ticks",120L);
        values.put("objective_FREIGHT_SUCCESS",5L);values.put("objective_FREIGHT_FAILED",1L);values.put("objective_FREIGHT_medal_3",2L);
        values.put("objective_TRAINING_best_score",100L);values.put("objective_TRAINING_FAILED",-2L);
        CareerBranch combat=new CareerBranch(CareerBranch.Kind.COMBAT,k->values.getOrDefault(k,0L));
        check(combat.success==3&&combat.attempts()==6&&combat.bestTicks==120&&!combat.challenge()&&combat.target()==10,"combat legacy keys");
        CareerBranch freight=new CareerBranch(CareerBranch.Kind.FREIGHT,k->values.getOrDefault(k,0L));
        check(freight.success==5&&freight.attempts()==6&&freight.medal()==3&&freight.challenge()&&freight.progress()==5,"freight");
        CareerBranch training=new CareerBranch(CareerBranch.Kind.TRAINING,k->values.getOrDefault(k,0L));
        check(training.bestScore==100&&training.failed==0&&training.target()==1&&training.progress()==0,"training");
        values.put("result_WIN",Long.MAX_VALUE);
        CareerBranch capped=new CareerBranch(CareerBranch.Kind.COMBAT,k->values.getOrDefault(k,0L));
        check(capped.progress()==10&&capped.attempts()==Long.MAX_VALUE&&combat.success==3,"saturated totals and immutable view");
        check(!new CareerBranch(CareerBranch.Kind.CONVOY,k->0).challenge(),"no invented convoy challenge");
        System.out.println("Career branch snapshots passed");
    }
}
