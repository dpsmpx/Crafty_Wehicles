package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;

// All catalog IDs occur once. Prefer difficult same-category distractors.
final class ModelRecognition {
    static final int UNKNOWN=-1;
    static final class Question {
        final int target;
        final List<Integer> options;
        Question(int target,List<Integer> options){this.target=target;this.options=Collections.unmodifiableList(new ArrayList<>(options));}
    }
    private final PartCatalog catalog;
    final long seed;
    final boolean detailed,experienced;
    private final List<Question> questions=new ArrayList<>();
    private final List<Integer> answers=new ArrayList<>();
    ModelRecognition(PartCatalog catalog,long seed,boolean detailed,boolean experienced,PartCatalog.Translate translate){
        this.catalog=catalog;this.seed=seed;this.detailed=detailed;this.experienced=experienced;
        Random random=new Random(seed);
        List<Integer> order=new ArrayList<>();
        for(int i=0;i<catalog.parts.size();i++)order.add(i);
        Collections.shuffle(order,random);
        for(int target:order){
            PartCatalog.Part part=catalog.parts.get(target);
            List<Integer> same=new ArrayList<>(),other=new ArrayList<>();
            for(int i=0;i<catalog.parts.size();i++)if(i!=target)
                (part.category.equals(catalog.parts.get(i).category)?same:other).add(i);
            Collections.shuffle(same,random);Collections.shuffle(other,random);same.addAll(other);
            List<Integer> options=new ArrayList<>();options.add(target);
            Set<String> labels=new HashSet<>();labels.add(translate.label(part.name));
            for(int candidate:same){
                if(labels.add(translate.label(catalog.parts.get(candidate).name)))options.add(candidate);
                if(options.size()==4)break;
            }
            Collections.shuffle(options,random);questions.add(new Question(target,options));
        }
    }
    int total(){return questions.size();}
    int answered(){return answers.size();}
    boolean complete(){return answered()==total();}
    Question current(){return complete()?null:questions.get(answered());}
    boolean answer(int expected,int selected){
        Question q=current();
        if(q==null||expected!=answered()||(selected!=UNKNOWN&&!q.options.contains(selected)))return false;
        answers.add(selected);return true;
    }
    String report(String build,String reason,String language){
        int correct=0,unknown=0;
        for(int i=0;i<answers.size();i++){if(answers.get(i)==questions.get(i).target)correct++;if(answers.get(i)==UNKNOWN)unknown++;}
        StringBuilder out=new StringBuilder("CV_MODEL_RECOGNITION1\n");
        out.append("build=").append(ModelReview.clean(build,256)).append(" seed=").append(seed)
            .append(" mode=").append(detailed?"detailed":"legacy").append(" experienced=").append(experienced)
            .append(" language=").append(ModelReview.clean(language,16)).append(" texture=true orientation=0 health=100 state=-1\n");
        out.append("status=").append(complete()?"complete":ModelReview.clean(reason,64)).append(" answered=").append(answered())
            .append(" total=").append(total()).append(" correct=").append(correct).append(" incorrect=").append(answered()-correct-unknown)
            .append(" unknown=").append(unknown).append(" accuracy_pct=")
            .append(answered()==0?"N/A":String.format(Locale.ROOT,"%.2f",100.0*correct/answered())).append('\n');
        out.append("Exact-name multiple choice, same-category distractors preferred; not free recall or proof of novice recognition.\n");
        out.append("target\tcategory\toptions\tanswer\tresult\n");
        for(int i=0;i<questions.size();i++){
            Question q=questions.get(i);PartCatalog.Part part=catalog.parts.get(q.target);
            out.append(part.id).append('\t').append(part.category).append('\t');
            for(int k=0;k<q.options.size();k++){if(k>0)out.append(',');out.append(catalog.parts.get(q.options.get(k)).id);}
            out.append('\t');
            if(i>=answers.size())out.append("-\tunanswered");
            else{int a=answers.get(i);out.append(a==UNKNOWN?"unknown":catalog.parts.get(a).id).append('\t').append(a==UNKNOWN?"unknown":a==q.target?"correct":"incorrect");}
            out.append('\n');
        }
        return out.toString();
    }
}
