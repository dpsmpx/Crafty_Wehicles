package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.View;
import android.view.WindowManager;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

// UI-thread editor dialogs. Activity retains live mode checks, draft replacement,
// native command routing and all storage ownership.
final class EditorBrowserDialogs {
    private final Activity activity;
    private final Function<String,String> translate,designReport;
    private final Function<String[],String[]> labels;
    private final IntUnaryOperator density;
    private final Supplier<View> hud;
    private final BooleanSupplier mapAllowed,templateAllowed,russian,trialAllowed;
    private final Supplier<EditorUiState.MapHud> mapStatus;
    private final Runnable prepareMap,backToLibrary,clear;
    private final Consumer<EditorUiState.MapTool> mapSelection;
    private final Consumer<String> inspectTemplate,startTrial;
    private final BiConsumer<String,String> applyTemplate;
    private int templateCategory;
    private String templateSearch="";
    EditorBrowserDialogs(Activity activity,Function<String,String> translate,Function<String[],String[]> labels,
        IntUnaryOperator density,Supplier<View> hud,BooleanSupplier mapAllowed,
        Supplier<EditorUiState.MapHud> mapStatus,Runnable prepareMap,Consumer<EditorUiState.MapTool> mapSelection,
        BooleanSupplier templateAllowed,BooleanSupplier russian,Runnable backToLibrary,Consumer<String> inspectTemplate,
        Function<String,String> designReport,BiConsumer<String,String> applyTemplate,
        BooleanSupplier trialAllowed,Runnable clear,Consumer<String> startTrial){
        this.activity=activity;this.translate=translate;this.labels=labels;this.density=density;this.hud=hud;
        this.mapAllowed=mapAllowed;this.mapStatus=mapStatus;this.prepareMap=prepareMap;this.mapSelection=mapSelection;
        this.templateAllowed=templateAllowed;this.russian=russian;this.backToLibrary=backToLibrary;
        this.inspectTemplate=inspectTemplate;this.designReport=designReport;this.applyTemplate=applyTemplate;
        this.trialAllowed=trialAllowed;this.clear=clear;this.startTrial=startTrial;
    }
    private String tr(String s){return translate.apply(s);}
    private String[] tr(String[] s){return labels.apply(s);}
    private int dp(int value){return density.applyAsInt(value);}

    void mapToolMenu(){
        if(!mapAllowed.getAsBoolean())return;
        prepareMap.run();
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        LinearLayout filters=new LinearLayout(activity);
        Spinner category=new Spinner(activity);category.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,tr(EditorUiState.MapTool.CATEGORIES)));
        category.setContentDescription(tr("Map tool category"));filters.addView(category,new LinearLayout.LayoutParams(0,-2,1));
        EditText search=new EditText(activity);search.setSingleLine(true);search.setHint(tr("Search map tools"));
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);filters.addView(search,new LinearLayout.LayoutParams(0,-2,1));
        form.addView(filters);
        ListView list=new ListView(activity);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<EditorUiState.MapTool> visible=new java.util.ArrayList<>();
        AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr("Map tools")).setView(form).setNegativeButton(tr("Close"),null).create();
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int i){return visible.get(i);}
            public long getItemId(int i){return i;}
            public View getView(int i,View old,android.view.ViewGroup parent){
                TextView text=old instanceof TextView?(TextView)old:new TextView(activity);
                EditorUiState.MapTool tool=visible.get(i);
                EditorUiState.MapHud current=mapStatus.get();
                boolean active=current!=null&&tool.active(current.tool);
                text.setText((active?"● ":"")+tr(tool.label)+"  ·  "+tr(EditorUiState.MapTool.CATEGORIES[tool.category]));
                text.setTextColor(active?0xffa4efbb:CvPalette.TEXT);text.setTextSize(15);text.setPadding(dp(8),dp(6),dp(8),dp(6));text.setMinHeight(dp(48));return text;
            }
        };
        list.setAdapter(adapter);
        EditorUiState.MapTool.SearchIndex index=new EditorUiState.MapTool.SearchIndex(this::tr);
        Runnable refresh=()->{java.util.List<EditorUiState.MapTool> next=index.matching(category.getSelectedItemPosition(),search.getText().toString());
            if(!visible.equals(next)){visible.clear();visible.addAll(next);adapter.notifyDataSetChanged();}};
        category.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> p){}
        });
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        list.setOnItemClickListener((parent,v,i,id)->{
            if(!mapAllowed.getAsBoolean()||i<0||i>=visible.size())return;
            EditorUiState.MapTool tool=visible.get(i);dialog.dismiss();
            mapSelection.accept(tool);
        });
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){
            dialog.getWindow().setLayout(Math.min(hud.get().getWidth(),dp(640)),Math.max(dp(180),hud.get().getHeight()-dp(24)));
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
    }

    void vehicleTemplates(){
        if(!templateAllowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        LinearLayout filters=new LinearLayout(activity);
        Spinner category=new Spinner(activity);category.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,tr(VehicleTemplates.TEMPLATE_CATEGORIES)));
        category.setSelection(templateCategory);category.setContentDescription(tr("Template category"));filters.addView(category,new LinearLayout.LayoutParams(0,-2,1));
        EditText search=new EditText(activity);search.setSingleLine(true);search.setHint(tr("Search templates"));search.setText(templateSearch);
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);filters.addView(search,new LinearLayout.LayoutParams(0,-2,1));
        form.addView(filters);
        TextView count=new TextView(activity);form.addView(count);
        ListView list=new ListView(activity);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<Integer> visible=new java.util.ArrayList<>();
        final VehicleTemplates.SearchIndex templateIndex=new VehicleTemplates.SearchIndex(russian.getAsBoolean());
        AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr("Vehicle templates")).setView(form).setNegativeButton(tr("Back"),(d,w)->backToLibrary.run()).create();
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int i){return visible.get(i);}
            public long getItemId(int i){return visible.get(i);}
            public View getView(int i,View old,android.view.ViewGroup parent){
                TextView text=old instanceof TextView?(TextView)old:new TextView(activity);
                int index=visible.get(i);
                text.setText(templateIndex.label(index));
                text.setTextSize(15);text.setTextColor(CvPalette.TEXT);text.setPadding(dp(8),dp(6),dp(8),dp(6));text.setMinHeight(dp(48));return text;
            }
        };
        list.setAdapter(adapter);
        Runnable refresh=()->{
            templateCategory=Math.max(0,category.getSelectedItemPosition());templateSearch=search.getText().toString();
            java.util.List<Integer> next=templateIndex.matching(templateCategory,templateSearch);
            if(!visible.equals(next)){visible.clear();visible.addAll(next);adapter.notifyDataSetChanged();}
            String summary=tr("Matching templates")+": "+visible.size()+" / "+VehicleTemplates.TEMPLATE_IDS.length;
            if(!summary.contentEquals(count.getText()))count.setText(summary);
        };
        category.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> p){}
        });
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        list.setOnItemClickListener((parent,v,i,id)->{
            if(!templateAllowed.getAsBoolean()||i<0||i>=visible.size())return;
            String selected=VehicleTemplates.TEMPLATE_IDS[visible.get(i)];dialog.dismiss();inspectTemplate.accept(selected);
        });
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){
            dialog.getWindow().setLayout(Math.min(hud.get().getWidth(),dp(640)),Math.max(dp(180),hud.get().getHeight()-dp(24)));
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
    }

    void templatePreview(String raw){
        int split=raw.indexOf('\n');if(split<0)return;
        String id=raw.substring(0,split);
        int index=VehicleTemplates.index(id);
        if(index<0)return;
        String name=VehicleTemplates.TEMPLATE_NAMES[index];
        new AlertDialog.Builder(activity).setTitle(tr(name)).setMessage(designReport.apply(raw.substring(split+1)))
            .setPositiveButton(tr("Use template"),(d,w)->{
                if(templateAllowed.getAsBoolean())applyTemplate.accept(name,id);
            }).setNegativeButton(tr("Back"),(d,w)->vehicleTemplates()).show();
    }

    void libraryName(String title,String initial,Consumer<String> action){
        EditText name=new EditText(activity);name.setSingleLine(true);name.setText(initial);
        name.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(48)});
        AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr(title)).setView(name).setPositiveButton(tr("Save"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            String clean=NamedLibrary.cleanName(name.getText().toString());
            if(clean==null){name.setError(tr("Enter a name (1–48 characters)"));return;}
            dialog.dismiss();action.accept(clean);
        });
    }

    void startDraftTrial(){
        if(!trialAllowed.getAsBoolean())return;
        clear.run();
        new AlertDialog.Builder(activity).setTitle(tr("Test current draft"))
            .setMessage(tr("Drive a disposable copy on the test yard. Your construction and selected map stay unchanged. Return to Garage to view the result or save."))
            .setPositiveButton(tr("Start run"),(d,w)->{
                if(!trialAllowed.getAsBoolean())return;
                startTrial.accept("");
            }).setNeutralButton(tr("Standard test"),(d,w)->{
                if(!trialAllowed.getAsBoolean())return;
                chooseStandardSurface();
            }).setNegativeButton(tr("Cancel"),null).show();
    }
    void chooseStandardSurface(){
        if(!trialAllowed.getAsBoolean())return;
        String[] names={"Asphalt","Grass","Gravel","Mud","Ice"};
        String[] profiles={"standard_v1","standard_v1_grass","standard_v1_gravel","standard_v1_mud","standard_v1_ice"};
        new AlertDialog.Builder(activity).setTitle(tr("Standard test surface"))
            .setItems(tr(names),(d,i)->{
                if(!trialAllowed.getAsBoolean())return;
                startTrial.accept(profiles[i]);
            }).setNegativeButton(tr("Cancel"),null).show();
    }
}
