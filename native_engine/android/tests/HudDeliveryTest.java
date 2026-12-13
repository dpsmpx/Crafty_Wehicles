package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.ArrayDeque;
import java.util.ArrayList;
import java.util.Arrays;

public final class HudDeliveryTest {
    private static void check(boolean ok,String label){if(!ok)throw new AssertionError(label);}
    public static void main(String[] args) throws InterruptedException {
        ArrayDeque<Runnable> tasks=new ArrayDeque<>();
        ArrayList<String> values=new ArrayList<>();
        LatestUiValue<String> latest=new LatestUiValue<>(tasks::add,values::add);
        latest.publish(null);check(tasks.isEmpty(),"null ignored");
        Thread producer=new Thread(()->{
            for(int i=0;i<1000;i++)latest.publish(Integer.toString(i));
        });
        producer.start();producer.join();
        check(tasks.size()==1&&values.isEmpty(),"one queued UI task for burst");
        tasks.remove().run();
        check(values.equals(Arrays.asList("999"))&&tasks.isEmpty(),"latest report delivered");
        latest.publish("next");tasks.remove().run();
        check(values.equals(Arrays.asList("999","next")),"scheduling after drain");
        // Publish from inside the consumer: the finally path must not lose
        // the newer report even when no producer is left to schedule it.
        final class Reentrant {
            final ArrayDeque<Runnable> queue=new ArrayDeque<>();
            final ArrayList<String> received=new ArrayList<>();
            final LatestUiValue<String> mailbox=new LatestUiValue<>(queue::add,this::accept);
            void accept(String value){received.add(value);if(value.equals("a"))mailbox.publish("b");}
        }
        Reentrant reentrant=new Reentrant();
        reentrant.mailbox.publish("a");reentrant.queue.remove().run();
        check(reentrant.queue.size()==1,"publication during drain rescheduled");
        reentrant.queue.remove().run();
        check(reentrant.received.equals(Arrays.asList("a","b"))&&reentrant.queue.isEmpty(),"no lost publication");
        HudTextCache cache=new HudTextCache();
        HudState first=new HudState("FPS 60",1,null,null,"Garage","Driving","diagnostics A");
        HudState second=new HudState("FPS 30",1,null,null,new String("Garage"),new String("Driving"),"diagnostics B");
        String ru=cache.render(first,true);
        check(ru.equals(UiLanguage.hud(first.gameplay(),true))&&ru==cache.render(second,true),"reuse translation on diagnostics/FPS change");
        check(cache.render(second,false).equals(second.gameplay()),"language invalidates translation");
        HudState changed=new HudState("FPS 30",1,null,null,"Garage","Mission","diagnostics B");
        check(cache.render(changed,true).equals(UiLanguage.hud(changed.gameplay(),true)),"game text invalidates translation");
        cache.clear();
        check(cache.render(first,true).equals(ru),"reset cache");
        String fixture="Garage | Driving\n\n | Garage | \n";
        String expected=UiLanguage.hud("Garage",true)+" | "+UiLanguage.hud("Driving",true)+"\n\n | "+UiLanguage.hud("Garage",true)+" | \n";
        check(UiLanguage.hud(fixture,true).equals(expected),"exact delimiter and blank-field parity");
        check(UiLanguage.hud(fixture,false)==fixture&&UiLanguage.hud(null,true)==null,"no translation in English and null");
    }
}
