package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

final class ConstructionDialogs extends EditorDialogUi {
    private int logicGraphChannel;
    private String logicGraphSearch="";
    private final Runnable closePartBrowser,closeInspector,transformSelection;
    private final Supplier<View> hud;
    ConstructionDialogs(Activity host,Function<String,String> translate,Function<String[],String[]> labels,BooleanSupplier allowed,BiConsumer<String,String> command,Consumer<String> message,Runnable clearInput,Buttons buttons,Runnable closePartBrowser,Runnable closeInspector,Runnable transformSelection,Supplier<View> hud){
        super(host,translate,labels,allowed,command,message,clearInput,buttons);
        this.closePartBrowser=closePartBrowser;this.closeInspector=closeInspector;this.transformSelection=transformSelection;this.hud=hud;
    }
    private boolean inspectorContext(){return allowed.getAsBoolean();}
    private void closePartBrowser(){closePartBrowser.run();}
    private void closeInspector(){closeInspector.run();}
    private void transformSelection(){transformSelection.run();}

    void logicGraphDialog(String message){
        SelectionInspector.LogicGraph graph=SelectionInspector.LogicGraph.parse(message);
        if(graph==null){editorMessage("Invalid logic overview");return;}
        if(!inspectorContext())return;
        closePartBrowser();closeInspector();clearInput();
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        String[] channels=new String[18];channels[0]=tr("All logic components");
        for(int i=1;i<=16;i++)channels[i]=tr("Channel")+" "+i;
        channels[17]=tr("Not configured");
        Spinner filter=new Spinner(host);filter.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,channels));
        filter.setSelection(Math.max(0,Math.min(17,logicGraphChannel)));filter.setContentDescription(tr("Channel filter"));
        EditText search=new EditText(host);search.setSingleLine(true);search.setHint(tr("Search logic components"));search.setText(logicGraphSearch);
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);
        LinearLayout filters=new LinearLayout(host);filters.addView(filter,new LinearLayout.LayoutParams(0,-2,1));filters.addView(search,new LinearLayout.LayoutParams(0,-2,1));form.addView(filters);
        TextView summary=new TextView(host);summary.setTextColor(CvPalette.TEXT);form.addView(summary);
        TextView note=new TextView(host);note.setTextColor(CvPalette.MUTED);note.setText(tr("Configured signals only. Power, damage and live values are not evaluated."));form.addView(note);
        ListView list=new ListView(host);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<SelectionInspector.LogicGraph.Node> visible=new java.util.ArrayList<>();
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Logic connections")).setView(form).setNegativeButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(d,w)->{if(inspectorContext())editCommand("logic_graph","");}).create();
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int i){return visible.get(i);}
            public long getItemId(int i){return visible.get(i).id;}
            public View getView(int i,View old,android.view.ViewGroup parent){
                TextView text=old instanceof TextView?(TextView)old:new TextView(host);
                SelectionInspector.LogicGraph.Node n=visible.get(i);
                StringBuilder details=new StringBuilder(tr(n.name)+" #"+n.id);
                if(!n.configured)details.append(" · ").append(tr("Not configured"));
                else{
                    if(n.has(SelectionInspector.LogicGraph.INPUT_A))details.append("\n").append(tr("Input A")).append(" ← ").append(n.a==0?tr("None"):tr("Channel")+" "+n.a);
                    if(n.has(SelectionInspector.LogicGraph.INPUT_B))details.append(" · ").append(tr("Input B")).append(" ← ").append(n.b==0?tr("None"):tr("Channel")+" "+n.b);
                    if(n.has(SelectionInspector.LogicGraph.OUTPUT))details.append("\n").append(tr("Output")).append(" → ").append(n.out==0?tr("None"):tr("Channel")+" "+n.out);
                    if(n.has(SelectionInspector.LogicGraph.MANUAL))details.append("\n").append(tr("Manual input slot")).append(": ").append(n.a==0?tr("None"):n.a);
                    if(n.has(SelectionInspector.LogicGraph.POSITION_BINDING))details.append("\n").append(tr("Position sensor binding")).append(": ").append(n.a==0?tr("None"):n.a);
                }
                text.setText(details);text.setTextColor(CvPalette.TEXT);text.setTextSize(15);text.setPadding(dp(8),dp(6),dp(8),dp(6));text.setMinHeight(dp(48));return text;
            }
        };
        list.setAdapter(adapter);
        Runnable refresh=()->{
            logicGraphChannel=Math.max(0,filter.getSelectedItemPosition());logicGraphSearch=search.getText().toString();
            visible.clear();visible.addAll(graph.filter(logicGraphChannel,logicGraphSearch,this::tr));adapter.notifyDataSetChanged();
            String heading=tr("Configured components")+": "+graph.configured()+"/"+graph.nodes.size()+" · "+tr("Shown")+": "+visible.size();
            if(logicGraphChannel>0&&logicGraphChannel<=16){
                int[] c=graph.counts(logicGraphChannel);
                heading+="\n"+tr("Signal sources")+": "+c[0]+" → "+tr("Channel")+" "+logicGraphChannel+" → "+tr("Signal consumers")+": "+c[1]+
                    "\n"+tr("Manual input slot")+": "+c[2]+" · "+tr("Position sensor binding")+": "+c[3];
                if(c[0]==0&&c[1]>0)heading+="\n"+tr("No configured signal source");
            }
            summary.setText(heading);
        };
        filter.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> p,View v,int i,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> p){}
        });
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        list.setOnItemClickListener((parent,v,i,id)->{
            if(!inspectorContext()||i>=visible.size())return;
            int part=visible.get(i).id;dialog.dismiss();editCommand("logic_graph_edit",Integer.toString(part));
        });
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){
            dialog.getWindow().setLayout(Math.min(hud.get().getWidth(),dp(640)),Math.max(dp(180),hud.get().getHeight()-dp(24)));
            dialog.getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
        }
    }

    void logicConfigDialog(String message){
        if(!inspectorContext())return;
        SelectionInspector.Logic state=SelectionInspector.Logic.parse(message.substring("LOGIC CONFIG\n".length()));
        if(state==null){editorMessage("Invalid logic settings");return;}
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        String[] choices=new String[17];choices[0]=tr("None");for(int i=1;i<=16;i++)choices[i]=tr("Channel")+" "+i;
        Spinner[] channels=new Spinner[3];String[] captions={"Input A","Input B","Output"};int[] values={state.a,state.b,state.out};
        for(int i=0;i<3;i++){
            TextView label=new TextView(host);label.setText(tr(captions[i]));form.addView(label);
            Spinner spin=new Spinner(host);spin.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,choices));
            spin.setSelection(values[i]);spin.setContentDescription(tr(captions[i]));form.addView(spin);channels[i]=spin;
        }
        TextView label=new TextView(host);label.setText(tr("Threshold (0–1)"));form.addView(label);
        EditText threshold=new EditText(host);threshold.setSingleLine(true);threshold.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
        threshold.setText(java.math.BigDecimal.valueOf(state.threshold).stripTrailingZeros().toPlainString());form.addView(threshold);
        TextView note=new TextView(host);note.setTextColor(CvPalette.MUTED);note.setText(tr("Channel 0 means no connection. Matching channel numbers share signals."));form.addView(note);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Logic settings")+" #"+state.id).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null)
            .setNeutralButton(tr("Logic connections"),(d,w)->{if(inspectorContext())editCommand("logic_graph","");}).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!inspectorContext()){dialog.dismiss();return;}
            try{
                double t=Double.parseDouble(threshold.getText().toString().trim().replace(',','.'));
                if(!SelectionInspector.Logic.validThreshold(t))throw new NumberFormatException();
                String payload=state.payload(channels[0].getSelectedItemPosition(),channels[1].getSelectedItemPosition(),channels[2].getSelectedItemPosition(),t);
                dialog.dismiss();editCommand("logic_set_checked",payload);
            }catch(NumberFormatException ex){threshold.setError(tr("Threshold must be 0–1"));}
        });
    }

    void logicChannelsDialog(String message){
        java.util.ArrayList<String> labels=new java.util.ArrayList<>(),ids=new java.util.ArrayList<>();
        for(String row:message.substring("LOGIC CHANNELS\n".length()).split("\n")){
            String[] fields=row.split("\t");if(fields.length!=3)continue;
            ids.add(fields[0]);labels.add("CH "+fields[0]+"  input "+fields[1]+"  output "+fields[2]);
        }
        labels.add("Enable automatic driving");labels.add("Disable automatic driving");
        new AlertDialog.Builder(host).setTitle(tr("Logic signals")).setItems(tr(labels.toArray(new String[0])),(d,n)->{
            if(n>=ids.size()){editCommand("logic_drive",n==ids.size()?"true":"false");return;}
            String[] levels={"0 (off)","0.5","1 (on)"},values={"0","0.5","1"};
            new AlertDialog.Builder(host).setTitle("Manual CH "+ids.get(n)).setItems(tr(levels),(dialog,i)->editCommand("logic_manual","["+ids.get(n)+","+values[i]+"]")).show();
        }).show();
    }

    void elementListDialog(String raw){
        if(!inspectorContext())return;
        SelectionInspector.ElementList model=SelectionInspector.ElementList.parse(raw);
        if(model==null){editorMessage("Invalid element list");return;}
        clearInput();
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        EditText search=new EditText(host);search.setSingleLine(true);search.setHint(tr("Search elements by name or #ID"));
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);form.addView(search);
        Spinner filter=new Spinner(host);filter.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.ElementList.CATEGORIES)));
        filter.setContentDescription(tr("Element category"));form.addView(filter);
        CheckBox focus=new CheckBox(host);focus.setText(tr("Focus camera on selection"));focus.setChecked(true);form.addView(focus);
        TextView count=new TextView(host);count.setTextColor(CvPalette.MUTED);form.addView(count);
        ListView list=new ListView(host);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<SelectionInspector.ElementList.Item> visible=new java.util.ArrayList<>();
        ArrayAdapter<String> rows=new ArrayAdapter<>(host,android.R.layout.simple_list_item_1);list.setAdapter(rows);
        Runnable refresh=()->{
            visible.clear();visible.addAll(model.filter(filter.getSelectedItemPosition(),search.getText().toString(),this::tr));
            rows.setNotifyOnChange(false);rows.clear();
            for(SelectionInspector.ElementList.Item item:visible)rows.add(item.label(this::tr));
            rows.notifyDataSetChanged();
            count.setText(visible.isEmpty()?tr("No matching elements"):visible.size()+" / "+model.items.size());
        };
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        filter.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> parent,View child,int position,long id){refresh.run();}
            public void onNothingSelected(AdapterView<?> parent){}
        });
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Construction elements")).setView(form).setNeutralButton(tr("Refresh"),(d,w)->{
            if(inspectorContext())editCommand("element_list","");
        }).setNegativeButton(tr("Close"),null).create();
        list.setOnItemClickListener((parent,view,position,id)->{
            if(!inspectorContext()||position<0||position>=visible.size())return;
            String payload=visible.get(position).payload();dialog.dismiss();
            editCommand(focus.isChecked()?"element_locate":"element_select",payload);
        });
        form.setFocusableInTouchMode(true);form.requestFocus();
        refresh.run();dialog.show();
        if(dialog.getWindow()!=null){dialog.getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);dialog.getWindow().setLayout(Math.min(hud.get().getWidth(),dp(520)),Math.max(dp(180),hud.get().getHeight()-dp(32)));}
    }

    void elementGroupDialog(String raw){
        if(!inspectorContext())return;
        SelectionInspector.ElementGroup group=SelectionInspector.ElementGroup.parse(raw);
        if(group==null){editorMessage("Invalid element list");return;}
        clearInput();
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        EditText search=new EditText(host);search.setSingleLine(true);search.setHint(tr("Search elements by name or #ID"));
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);form.addView(search);
        Spinner filter=new Spinner(host);filter.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.ElementList.CATEGORIES)));
        filter.setContentDescription(tr("Element category"));form.addView(filter);
        TextView count=new TextView(host);count.setTextColor(CvPalette.MUTED);form.addView(count);
        CheckBox selectedOnly=new CheckBox(host);selectedOnly.setText(tr("Selected elements only"));form.addView(selectedOnly);
        ListView list=new ListView(host);list.setChoiceMode(ListView.CHOICE_MODE_MULTIPLE);form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        java.util.ArrayList<SelectionInspector.ElementList.Item> visible=new java.util.ArrayList<>();
        ArrayAdapter<String> rows=new ArrayAdapter<>(host,android.R.layout.simple_list_item_multiple_choice);list.setAdapter(rows);
        Runnable refresh=()->{
            visible.clear();visible.addAll(group.list.filter(filter.getSelectedItemPosition(),search.getText().toString(),this::tr));
            if(selectedOnly.isChecked())visible.removeIf(item->!group.contains(item));
            rows.setNotifyOnChange(false);rows.clear();list.clearChoices();
            for(SelectionInspector.ElementList.Item item:visible)rows.add(item.label(this::tr));
            rows.notifyDataSetChanged();
            for(int i=0;i<visible.size();i++)list.setItemChecked(i,group.contains(visible.get(i)));
            count.setText(tr("Selected elements")+": "+group.count()+" / "+group.list.items.size()+" · "+tr("Matching elements")+": "+visible.size());
        };
        LinearLayout actions=new LinearLayout(host);
        Button add=menuButton("Select matching",()->{group.setVisible(visible,true);refresh.run();},false);
        Button remove=menuButton("Deselect matching",()->{group.setVisible(visible,false);refresh.run();},false);
        Button clear=menuButton("Clear selection",()->{group.clear();refresh.run();},false);
        for(Button b:new Button[]{add,remove,clear}){b.setTextSize(12);actions.addView(b,new LinearLayout.LayoutParams(0,-2,1));}
        form.addView(actions);
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh.run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        filter.setOnItemSelectedListener(new AdapterView.OnItemSelectedListener(){
            public void onItemSelected(AdapterView<?> parent,View child,int position,long id){refresh.run();}
            public void onNothingSelected(AdapterView<?> parent){}
        });
        selectedOnly.setOnCheckedChangeListener((b,checked)->refresh.run());
        list.setOnItemClickListener((parent,view,position,id)->{
            if(position<0||position>=visible.size())return;
            group.toggle(visible.get(position));refresh.run();
        });
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Edit group selection")).setView(form).setPositiveButton(tr("Apply"),(d,w)->{
            if(inspectorContext())editCommand("group_set",group.payload());
        }).setNegativeButton(tr("Cancel"),null).create();
        form.setFocusableInTouchMode(true);form.requestFocus();refresh.run();dialog.show();
        if(dialog.getWindow()!=null){dialog.getWindow().setSoftInputMode(android.view.WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN);dialog.getWindow().setLayout(Math.min(hud.get().getWidth(),dp(560)),Math.max(dp(180),hud.get().getHeight()-dp(32)));}
    }

    void paintDialog(String raw){
        SelectionInspector.Paint paint=SelectionInspector.Paint.parse(raw);
        if(paint==null){editorMessage("Invalid paint selection");return;}
        clearInput();
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        menuNote(form,tr("Affected parts")+": "+paint.count+" · "+tr(paint.common<0?"Mixed paint colors":SelectionInspector.Paint.NAMES[paint.common]));
        menuNote(form,"Only explicitly selected parts are painted.");
        RadioGroup choices=new RadioGroup(host);choices.setOrientation(RadioGroup.VERTICAL);
        for(int i=0;i<SelectionInspector.Paint.NAMES.length;i++){
            RadioButton radio=new RadioButton(host);radio.setId(100+i);radio.setText(tr(SelectionInspector.Paint.NAMES[i]));radio.setTextColor(CvPalette.TEXT);
            if(i>0){android.graphics.drawable.GradientDrawable swatch=new android.graphics.drawable.GradientDrawable();swatch.setColor(SelectionInspector.Paint.COLORS[i]);swatch.setSize(dp(26),dp(26));swatch.setCornerRadius(dp(4));radio.setCompoundDrawablesWithIntrinsicBounds(null,null,swatch,null);}
            choices.addView(radio);
        }
        if(paint.common>=0)choices.check(100+paint.common);
        form.addView(choices);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Paint parts")).setView(scroll).setPositiveButton(tr("Apply"),(d,w)->{
            String payload=paint.payload(choices.getCheckedRadioButtonId()-100);if(payload!=null&&inspectorContext())editCommand("paint_checked",payload);
        }).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(paint.common>=0);
        choices.setOnCheckedChangeListener((g,id)->dialog.getButton(AlertDialog.BUTTON_POSITIVE).setEnabled(id>=100&&id<109));
    }

    void erasePreviewDialog(String raw){
        SelectionInspector.ErasePreview preview=SelectionInspector.ErasePreview.parse(raw);
        if(preview==null){editCommand("placement_cancel","");editorMessage("Invalid group selection");return;}
        clearInput();
        String summary=tr("Affected parts")+": "+preview.parts+"\n"+tr("Affected nodes and ports")+": "+preview.nodes+"\n"+
            tr("Rigid connections")+": "+preview.beams+"\n"+tr("Flexible connections")+": "+preview.flex+"\n\n"+
            (preview.cab?tr("The cab will also be deleted. A cab is required for driving.")+"\n\n":"")+
            tr("Red elements will be deleted only after confirmation in the toolbar.");
        new AlertDialog.Builder(host).setTitle(tr("Deletion preview")).setMessage(summary)
            .setPositiveButton(tr("View preview"),null).setNegativeButton(tr("Cancel"),(d,w)->{
                if(inspectorContext())editCommand("placement_cancel","");
            }).setOnCancelListener(d->{if(inspectorContext())editCommand("placement_cancel","");}).show();
    }

    void groupScopeDialog(String raw){
        if(!inspectorContext())return;
        SelectionInspector.GroupScope scope=SelectionInspector.GroupScope.parse(raw);
        if(scope==null){editorMessage("Invalid group selection");return;}
        clearInput();
        String summary=tr("Selected elements")+": "+scope.selected+"\n"+tr("Affected parts")+": "+scope.parts+"\n"+
            tr("Affected nodes and ports")+": "+scope.nodes+"\n"+tr("Internal rigid connections")+": "+scope.beams+"\n"+
            tr("Internal flexible connections")+": "+scope.flex+"\n"+tr("Boundary rigid connections")+": "+scope.boundaryBeams+"\n"+
            tr("Boundary flexible connections")+": "+scope.boundaryFlex+"\n\n"+
            tr(scope.canMove()?"No boundary connection blocks movement or rotation.":"Movement and rotation require all boundary connections to be included.")+"\n"+
            tr(scope.canCopy()?"Copy includes internal connections only.":"Copy is unavailable because the selection includes a cab.")+"\n"+
            tr("Geometry and budget are checked separately in the preview.");
        AlertDialog.Builder dialog=new AlertDialog.Builder(host).setTitle(tr("Selection dependencies")).setMessage(summary)
            .setNegativeButton(tr("Close"),null).setPositiveButton(tr("Transform selection"),(d,w)->{if(inspectorContext())transformSelection();});
        if(!scope.canMove())dialog.setNeutralButton(tr("Include connected elements"),(d,w)->{
            if(inspectorContext())new AlertDialog.Builder(host).setMessage(tr("Expand selection across all connected frame links? This may select more of the vehicle."))
                .setPositiveButton(tr("Apply"),(a,b)->{if(inspectorContext())editCommand("group_expand","");}).setNegativeButton(tr("Cancel"),null).show();
        });
        dialog.show();
    }
}
