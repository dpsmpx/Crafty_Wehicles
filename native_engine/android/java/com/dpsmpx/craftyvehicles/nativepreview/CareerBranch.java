package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.function.ToLongFunction;

// Read-only snapshot of existing career aggregates; no migration or writes.
final class CareerBranch {
    enum Kind {COMBAT,ENGINEERING,FREIGHT,TRAINING,RACING,CONVOY,COMBINED}
    final Kind kind;
    final long success,failed,other,ticks,bestTicks,score,bestScore,gold,silver,bronze,activations,contacts,services;
    private static long n(ToLongFunction<String> read,String key){return Math.max(0,read.applyAsLong(key));}
    CareerBranch(Kind kind,ToLongFunction<String> read){
        this.kind=kind;
        String p="objective_"+kind.name()+"_";
        if(kind==Kind.COMBAT){
            success=n(read,"result_WIN");failed=n(read,"result_LOSS");other=n(read,"result_DRAW");
            ticks=n(read,"ticks");bestTicks=n(read,"combat_best_ticks");
            activations=n(read,"activations");contacts=n(read,"contacts");services=n(read,"services");
            score=bestScore=gold=silver=bronze=0;
        }else{
            success=n(read,p+"SUCCESS");failed=n(read,p+"FAILED");other=n(read,p+"TIMEOUT");
            ticks=n(read,p+"ticks");bestTicks=n(read,p+"best_ticks");
            score=n(read,p+"score");bestScore=n(read,p+"best_score");gold=n(read,p+"medal_3");silver=n(read,p+"medal_2");bronze=n(read,p+"medal_1");
            activations=contacts=services=0;
        }
    }
    long attempts(){return CareerProgress.attempts(success,failed,other);}
    boolean challenge(){return kind!=Kind.COMBAT&&kind!=Kind.CONVOY&&kind!=Kind.COMBINED;}
    int target(){int level=CareerProgress.level(success);return level==0?1:level==1?3:10;}
    int progress(){return (int)Math.min(success,target());}
    int medal(){return CareerProgress.bestMedal(gold,silver,bronze);}
}
