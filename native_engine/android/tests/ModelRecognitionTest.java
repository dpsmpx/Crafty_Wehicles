package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;
public final class ModelRecognitionTest {
    private static void check(boolean b){if(!b)throw new AssertionError();}
    public static void main(String[] args){
        StringBuilder raw=new StringBuilder();
        for(int i=0;i<75;i++)raw.append("p").append(i).append("\tPart ").append(i).append("\t")
            .append(i%2==0?"Structure and cab":"Drive and wheels").append("\t1x1x1\t1\n");
        PartCatalog catalog=PartCatalog.parse(raw.toString());
        ModelRecognition a=new ModelRecognition(catalog,123,true,false,x->x),b=new ModelRecognition(catalog,123,false,true,x->x);
        Set<Integer> seen=new HashSet<>();
        check(a.total()==75&&a.report("build A","cancelled","en").contains("accuracy_pct=N/A"));
        for(int i=0;i<75;i++){
            ModelRecognition.Question q=a.current(),r=b.current();
            check(q.target==r.target&&q.options.equals(r.options));
            check(seen.add(q.target)&&q.options.size()==4&&new HashSet<>(q.options).size()==4&&q.options.contains(q.target));
            for(int opt:q.options)check(catalog.parts.get(opt).category.equals(catalog.parts.get(q.target).category));
            check(!a.answer(i+1,q.target)&&!a.answer(i,999));
            check(a.answer(i,i==0?ModelRecognition.UNKNOWN:i==1?q.options.stream().filter(x->x!=q.target).findFirst().get():q.target));
            check(b.answer(i,r.target));
        }
        check(a.complete()&&a.current()==null&&!a.answer(75,0));
        check(a.report("build A","complete","ru").contains("answered=75 total=75 correct=73 incorrect=1 unknown=1 accuracy_pct=97.33"));
        check(b.report("build A","complete","en").contains("mode=legacy experienced=true"));
        PartCatalog tiny=PartCatalog.parse("a\tA\tStructure and cab\t1\t1\nb\tB\tDrive and wheels\t1\t1\n");
        ModelRecognition partial=new ModelRecognition(tiny,5,true,false,x->"same");
        check(partial.current().options.size()==1&&partial.answer(0,ModelRecognition.UNKNOWN));
        check(partial.report("build","cancelled","en").contains("status=cancelled answered=1 total=2 correct=0 incorrect=0 unknown=1"));
        System.out.println("model recognition checks passed");
    }
}
