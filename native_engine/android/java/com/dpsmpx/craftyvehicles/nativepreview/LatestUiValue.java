package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.concurrent.Executor;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;
import java.util.function.Consumer;

// One pending latest value and at most one scheduled drain. The consumer
// owns UI state; producers never read or mutate it. Null means no report.
final class LatestUiValue<T> {
    private final AtomicReference<T> pending=new AtomicReference<>();
    private final AtomicBoolean queued=new AtomicBoolean();
    private final Executor dispatch;
    private final Consumer<T> consumer;
    private final Runnable drain=this::drain;
    LatestUiValue(Executor dispatch,Consumer<T> consumer){
        this.dispatch=dispatch;this.consumer=consumer;
    }
    void publish(T value){
        if(value==null)return;
        pending.set(value);
        schedule();
    }
    private void schedule(){
        if(queued.compareAndSet(false,true))dispatch.execute(drain);
    }
    private void drain(){
        try{
            T value=pending.getAndSet(null);
            if(value!=null)consumer.accept(value);
        }finally{
            queued.set(false);
            if(pending.get()!=null)schedule();
        }
    }
}
