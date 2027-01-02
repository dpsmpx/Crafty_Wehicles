package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

final class MapEditorDialogs extends EditorDialogUi {
    MapEditorDialogs(Activity host,Function<String,String> translate,Function<String[],String[]> labels,BooleanSupplier allowed,BiConsumer<String,String> command,Consumer<String> message,Runnable clearInput,Buttons buttons){
        super(host,translate,labels,allowed,command,message,clearInput,buttons);
    }
    private static String briefNumber(String number){return ReportText.briefNumber(number);}

    private static final String[] TANK_GOALS={"Destroy all rivals before time runs out","Survive until time runs out"};
    private static final String[] TANK_STYLES={UiActionCatalog.BotProfile.STANDARD.label,UiActionCatalog.BotProfile.LEARNER.label,
        UiActionCatalog.BotProfile.PRESSURE.label,UiActionCatalog.BotProfile.DISTANCE.label};

    void tankScenario(String raw){
        EditorUiState.TankScenario s=EditorUiState.TankScenario.parse(raw);
        if(s==null){editorMessage("Invalid tank scenario");return;}
        clearInput();
        String[] rows={tr("Play scenario"),tr("Scenario rules"),tr("Vehicle spawn"),
            tr("Rival start")+"  "+s.rivals+" / 3",tr("Patrol point")+"  "+s.patrol+" / 8",
            tr("Cover position")+"  "+s.cover+" / 6",tr("Check routes"),
            tr("Remove last rival"),tr("Remove last patrol point"),tr("Remove last cover position"),tr("Clear tank scenario")};
        String summary=tr(TANK_GOALS[s.rule])+" · "+s.seconds+" "+tr("sec")+"\n"+tr(TANK_STYLES[s.profile]);
        new AlertDialog.Builder(host).setTitle(summary).setItems(rows,(dialog,i)->{
            if(!allowed.getAsBoolean())return;
            if(i==0){editCommand("match_tanks","map");return;}
            if(i==1){tankRules(s);return;}
            if(i<6){
                String[] tools={"spawn","tank_rival","tank_patrol","tank_cover"};
                editCommand("map_tool",tools[i-2]);return;
            }
            if(i==6){editCommand("map_tanks_check","");return;}
            if((i==7&&s.rivals==0)||(i==8&&s.patrol==0)||(i==9&&s.cover==0))return;
            final int operation=new int[]{1,2,4,3}[i-7];
            new AlertDialog.Builder(host).setTitle(rows[i]).setMessage(tr("Undo is available in the map editor."))
                .setPositiveButton(tr("Delete"),(d,w)->{
                    if(allowed.getAsBoolean())editCommand("map_tanks_set",s.payload(s.seconds,s.rule,s.profile,operation));
                }).setNegativeButton(tr("Cancel"),null).show();
        }).setNegativeButton(tr("Close"),null).show();
    }
    private Spinner tankChoice(LinearLayout form,String[] values,int selected){
        Spinner picker=new Spinner(host);
        picker.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(values)));
        picker.setSelection(selected);form.addView(picker);return picker;
    }
    private void tankRules(EditorUiState.TankScenario s){
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        form.setPadding(dp(16),dp(8),dp(16),dp(8));
        TextView help=new TextView(host);
        help.setText(tr("Place 1–3 rivals at least 6 m apart. Rivals fight each other and follow the patrol loop while searching.")+"\n\n"+tr("Add up to six cover positions. Stay unseen inside each circle for 0.75 s in order."));
        form.addView(help);
        Spinner goal=tankChoice(form,TANK_GOALS,s.rule);
        int[] seconds={30,60,90,120,s.seconds};
        int selected=4;
        for(int i=0;i<4;i++)if(seconds[i]==s.seconds)selected=i;
        String[] times=new String[selected==4?5:4];
        for(int i=0;i<times.length;i++)times[i]=seconds[i]+" "+tr("sec");
        Spinner timer=tankChoice(form,times,selected);
        Spinner style=tankChoice(form,TANK_STYLES,s.profile);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        new AlertDialog.Builder(host).setTitle(tr("Scenario rules")).setView(scroll)
            .setPositiveButton(tr("Apply"),(d,w)->{
                if(allowed.getAsBoolean())editCommand("map_tanks_set",s.payload(seconds[timer.getSelectedItemPosition()],
                    goal.getSelectedItemPosition(),style.getSelectedItemPosition(),0));
            }).setNegativeButton(tr("Cancel"),null).show();
    }

    void mapLinksDialog(String raw,int selectedIndex){
        SelectionInspector.MapLinks model=SelectionInspector.MapLinks.parse(raw);
        if(model==null){editorMessage("Invalid map links");return;}
        clearInput();
        if(selectedIndex!=0){
            if(selectedIndex<=model.items.size())mapLinkSettings(model,model.items.get(selectedIndex-1));
            else editorMessage("Invalid map links");
            return;
        }
        String[] rows=new String[model.items.size()+1];rows[0]=tr("New map link");
        for(int i=0;i<model.items.size();i++){
            SelectionInspector.MapLinks.Item item=model.items.get(i);
            rows[i+1]="#"+item.index+" · "+tr(SelectionInspector.MapLinks.KINDS[item.kind])+" · #"+item.a+" ↔ "+(item.b==0?tr("World anchor"):"#"+item.b);
        }
        new AlertDialog.Builder(host).setTitle(tr("Map link inspector")).setItems(rows,(d,i)->{
            if(!allowed.getAsBoolean())return;
            if(i==0&&model.bodies.isEmpty()){editorMessage("Add a dynamic map object first");return;}
            mapLinkSettings(model,i==0?null:model.items.get(i-1));
        }).setNegativeButton(tr("Close"),null).setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_links_ui","")).show();
    }

    void mapLinkSettings(SelectionInspector.MapLinks model,SelectionInspector.MapLinks.Item item){
        if(!allowed.getAsBoolean()||model.bodies.isEmpty())return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);help.setText(tr("Anchors are world coordinates. Only dynamic bodies and a fixed world anchor are supported."));form.addView(help);
        String[] aNames=new String[model.bodies.size()],bNames=new String[model.bodies.size()+1];bNames[0]=tr("World anchor");
        int aIndex=0,bIndex=model.bodies.size()>1?2:0;
        for(int i=0;i<model.bodies.size();i++){
            int id=model.bodies.get(i).id;aNames[i]="#"+id;bNames[i+1]="#"+id;
            if(item!=null&&item.a==id)aIndex=i;if(item!=null&&item.b==id)bIndex=i+1;
        }
        if(item!=null&&item.b==0)bIndex=0;
        TextView aLabel=new TextView(host);aLabel.setText(tr("Body A"));form.addView(aLabel);
        Spinner a=new Spinner(host);a.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,aNames));a.setSelection(aIndex);form.addView(a);
        TextView bLabel=new TextView(host);bLabel.setText(tr("Body B"));form.addView(bLabel);
        Spinner b=new Spinner(host);b.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,bNames));b.setSelection(bIndex);form.addView(b);
        Spinner kind=new Spinner(host);kind.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(SelectionInspector.MapLinks.KINDS)));kind.setSelection(item==null?1:item.kind);form.addView(kind);
        String[] labels={"Anchor A X (m)","Anchor A Y (m)","Anchor A Z (m)","Anchor B X (m)","Anchor B Y (m)","Anchor B Z (m)",
            "Rest length (m)","Stiffness","Damping","Maximum force","Break force"};
        double[] initial=new double[11];
        if(item!=null){System.arraycopy(item.anchors,0,initial,0,6);System.arraycopy(item.profile,0,initial,6,5);}
        else{
            double[] p=model.bodies.get(aIndex).center,q=bIndex==0?new double[]{Math.max(-1000,Math.min(1000,p[0]+1)),p[1],p[2]}:model.bodies.get(bIndex-1).center;
            System.arraycopy(p,0,initial,0,3);System.arraycopy(q,0,initial,3,3);
            initial[6]=Math.max(0.05,Math.min(100,Math.hypot(Math.hypot(p[0]-q[0],p[1]-q[1]),p[2]-q[2])));initial[9]=4000;initial[10]=8000;
        }
        EditText[] fields=new EditText[11];
        Button centers=menuButton("Use body centers",()->{
            double[] p=model.bodies.get(a.getSelectedItemPosition()).center;
            for(int j=0;j<3;j++)fields[j].setText(java.math.BigDecimal.valueOf(p[j]).stripTrailingZeros().toPlainString());
            int at=b.getSelectedItemPosition();
            if(at>0){double[] q=model.bodies.get(at-1).center;for(int j=0;j<3;j++)fields[j+3].setText(java.math.BigDecimal.valueOf(q[j]).stripTrailingZeros().toPlainString());}
        },false);form.addView(centers);
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|(i<6?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(java.math.BigDecimal.valueOf(initial[i]).stripTrailingZeros().toPlainString());form.addView(field);fields[i]=field;
        }
        kind.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int i,long id){fields[7].setEnabled(i==0);fields[8].setEnabled(i!=1);}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        TextView note=new TextView(host);form.addView(note);ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog.Builder builder=new AlertDialog.Builder(host).setTitle(tr(item==null?"New map link":"Map link inspector")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null);
        if(item!=null)builder.setNeutralButton(tr("Delete"),null);
        AlertDialog dialog=builder.create();dialog.show();
        if(item!=null)dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            new AlertDialog.Builder(host).setTitle(tr("Delete map link?")).setPositiveButton(tr("Delete"),(d,w)->{
                dialog.dismiss();if(allowed.getAsBoolean())editCommand("map_link_delete",model.deletion(item));
            }).setNegativeButton(tr("Cancel"),null).show();
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                int type=kind.getSelectedItemPosition(),target=b.getSelectedItemPosition();
                double[] p=new double[6],f=new double[5];
                for(int i=0;i<6;i++)p[i]=Double.parseDouble(fields[i].getText().toString().trim());
                for(int i=0;i<5;i++)f[i]=i==1&&type!=0||i==2&&type==1?0:Double.parseDouble(fields[i+6].getText().toString().trim());
                String payload=model.payload(item==null?0:item.index,model.bodies.get(a.getSelectedItemPosition()).id,target==0?0:model.bodies.get(target-1).id,type,p,f);
                dialog.dismiss();editCommand("map_link_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map links"));}
        });
    }

    void mapOperationDialog(String raw){
        EditorUiState.MapOperation m=EditorUiState.MapOperation.parse(raw);
        if(m==null){editorMessage("Invalid map operation");return;}
        clearInput();
        String kind=tr(new String[]{"Object","Bridge","Checkpoint"}[m.kind])+" #"+m.id;
        String dependencies=tr("Dependent links")+": "+m.links+" · "+tr("Dependent checkpoints")+": "+m.goals+" · "+tr("Targets")+": "+m.targets;
        if(m.operation.equals("erase")){
            new AlertDialog.Builder(host).setTitle(tr("Delete selection")).setMessage(kind+"\n"+dependencies+"\n"+tr("Delete this element and its dependent references? Undo is available."))
                .setPositiveButton(tr("Delete"),(d,w)->{if(allowed.getAsBoolean())editCommand("map_operation_checked",m.payload(0,0,0));})
                .setNegativeButton(tr("Cancel"),null).show();return;
        }
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);help.setText(kind+"\n"+dependencies+"\n"+tr("Copy preserves element properties. External links and dependent checkpoints are not copied. Checkpoint copies keep their cargo binding."));form.addView(help);
        EditText[] fields=new EditText[3];
        for(int i=0;i<3;i++){
            TextView label=new TextView(host);label.setText(tr(new String[]{"Offset X (m)","Offset Y (m)","Offset Z (m)"}[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setText(i==0?"5":"0");form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(host);form.addView(note);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Duplicate map element")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double[] offset=new double[3];for(int i=0;i<3;i++)offset[i]=Double.parseDouble(fields[i].getText().toString().trim());
                String payload=m.payload(offset[0],offset[1],offset[2]);dialog.dismiss();editCommand("map_operation_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map operation"));}
        });
    }

    void mapGoalsDialog(String raw,int selectedId){
        String[] rows=raw.split("\\n",-1),header=rows[0].split("\\t",-1);
        if(header.length!=2)return;
        try{
            int count=Integer.parseInt(header[1]);if(count<0||count>64||rows.length!=count+2)return;
            String[] names=new String[count];String[][] values=new String[count][];
            for(int i=0;i<count;i++){
                values[i]=rows[i+1].split("\\t",-1);if(values[i].length!=9)return;
                String[] g=values[i];
                names[i]=(i+1)+" — "+("0".equals(g[0])?tr("Vehicle"):tr("Cargo / object")+" #"+g[0])+" ("+briefNumber(g[1])+", "+briefNumber(g[3])+")";
            }
            String[] cargo=rows[count+1].split("\\t",-1);
            if(cargo.length<1||cargo.length>129)return;
            if(selectedId!=0){
                if(selectedId<=count)goalSettings(header[0],count,selectedId-1,values[selectedId-1],cargo);
                else editorMessage("Invalid map selection");
                return;
            }
            AlertDialog.Builder list=new AlertDialog.Builder(host).setTitle(tr("Edit checkpoints")).setNegativeButton(tr("Close"),null);
            if(count==0)list.setMessage(tr("Add a checkpoint using the map tool first"));
            else list.setItems(names,(d,i)->goalSettings(header[0],count,i,values[i],cargo));
            list.show();
        }catch(NumberFormatException ignored){}
    }

    void goalSettings(String revision,int count,int index,String[] g,String[] cargo){
        if(!allowed.getAsBoolean())return;
        java.util.ArrayList<String> ids=new java.util.ArrayList<>(java.util.Arrays.asList(cargo));
        if(!ids.contains(g[0]))ids.add(g[0]); // preserve existing imported object/bridge goals
        String[] choices=new String[ids.size()];
        for(int i=0;i<choices.length;i++)choices[i]="0".equals(ids.get(i))?tr("Vehicle"):tr("Cargo / object")+" #"+ids.get(i);
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        TextView bodyLabel=new TextView(host);bodyLabel.setText(tr("Goal object"));form.addView(bodyLabel);
        Spinner body=new Spinner(host);body.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,choices));body.setSelection(ids.indexOf(g[0]));form.addView(body);
        TextView condLabel=new TextView(host);condLabel.setText(tr("Attachment condition"));form.addView(condLabel);
        Spinner condition=new Spinner(host);condition.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Any attachment state","Must be attached","Must be released"})));
        condition.setSelection(Math.max(0,Math.min(2,Integer.parseInt(g[8]))));form.addView(condition);
        String[] positions=new String[count];for(int i=0;i<count;i++)positions[i]=Integer.toString(i+1);
        TextView orderLabel=new TextView(host);orderLabel.setText(tr("Checkpoint order"));form.addView(orderLabel);
        Spinner order=new Spinner(host);order.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,positions));order.setSelection(index);form.addView(order);
        String[] labels={"X (m)","Y (m)","Z (m)","Goal radius","Vertical tolerance","Maximum goal speed","Hold duration"};
        EditText[] fields=new EditText[labels.length];
        for(int i=0;i<labels.length;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setText(g[i+1]);form.addView(field);fields[i]=field;
        }
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        TextView note=new TextView(host);form.addView(note);
        double[] minimum={-1000,-100,-1000,0.1,0.1,0,0},maximum={1000,100,1000,100,100,100,60};
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Checkpoint settings")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                long selectedId=Long.parseLong(ids.get(body.getSelectedItemPosition()));
                int cond=condition.getSelectedItemPosition();
                if(selectedId==0&&cond!=0)throw new NumberFormatException();
                org.json.JSONArray args=new org.json.JSONArray().put(revision).put(index+1).put(order.getSelectedItemPosition()+1).put(selectedId);
                for(int i=0;i<fields.length;i++){
                    double n=Double.parseDouble(fields[i].getText().toString().trim());
                    if(!Double.isFinite(n)||n<minimum[i]||n>maximum[i])throw new NumberFormatException();
                    args.put(n);
                }
                args.put(cond);dialog.dismiss();editCommand("map_goal_set",args.toString());
            }catch(org.json.JSONException|NumberFormatException ex){note.setText(tr("Invalid goal settings"));}
        });
    }

    void heightBrush(String raw){
        if(!allowed.getAsBoolean())return;
        EditorUiState.HeightBrush data=EditorUiState.HeightBrush.parse(raw);if(data==null)return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        Spinner mode=new Spinner(host);mode.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Raise terrain","Lower terrain","Level terrain"})));mode.setSelection(data.mode);form.addView(mode);
        Spinner radius=new Spinner(host);radius.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"1 × 1","3 × 3","5 × 5","7 × 7"}));radius.setSelection(data.radius);form.addView(radius);
        TextView stepLabel=new TextView(host);stepLabel.setText(tr("Height step (m)")+ " (0.1 … 2)");form.addView(stepLabel);
        EditText step=new EditText(host);step.setSingleLine(true);step.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);step.setText(Double.toString(data.step));form.addView(step);
        TextView levelLabel=new TextView(host);levelLabel.setText(tr("Level height (m)")+" (−20 … 20)");form.addView(levelLabel);
        EditText level=new EditText(host);level.setSingleLine(true);level.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);level.setText(Double.toString(data.level));form.addView(level);
        TextView note=new TextView(host);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Height brush settings")).setView(form).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                String payload=EditorUiState.HeightBrush.payload(mode.getSelectedItemPosition(),radius.getSelectedItemPosition(),
                    Double.parseDouble(step.getText().toString().trim()),Double.parseDouble(level.getText().toString().trim()));
                dialog.dismiss();editCommand("map_height_config",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid height brush"));}
        });
    }

    void surfaceBrush(String raw){
        if(!allowed.getAsBoolean())return;
        String[] parts=raw.split("\\t",-1);if(parts.length!=2)return;
        final int material,brush;try{material=Integer.parseInt(parts[0]);brush=Integer.parseInt(parts[1]);}catch(NumberFormatException ex){return;}
        if(material<0||material>5||brush<0||brush>3)return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        Spinner surface=new Spinner(host);surface.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Asphalt","Grass","Gravel","Mud","Ice","Sand"})));surface.setSelection(material);form.addView(surface);
        Spinner radius=new Spinner(host);radius.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"1 × 1","3 × 3","5 × 5","7 × 7"}));radius.setSelection(brush);form.addView(radius);
        new AlertDialog.Builder(host).setTitle(tr("Surface brush")).setView(form).setPositiveButton(tr("Apply"),(d,w)->{
            if(allowed.getAsBoolean())editCommand("map_paint_config",new org.json.JSONArray().put(surface.getSelectedItemPosition()).put(radius.getSelectedItemPosition()).toString());
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void mapRulesDialog(String row){
        if(!allowed.getAsBoolean())return;
        String[] snapshot=row.split("\\t",-1);if(snapshot.length!=8||!snapshot[0].matches("[0-9]{1,20}"))return;
        final int goals;try{goals=Integer.parseInt(snapshot[1]);}catch(NumberFormatException ex){return;}
        if(goals<0||goals>64)return;
        String[] labels={"Time limit (seconds; 0 unlimited)","Max blocks + beams (0 unlimited)","Max mass (kg; 0 unlimited)",
            "Minimum block integrity (0 to 1)","Gold time (0 disabled)","Silver time (0 disabled)"};
        String[] bounds={"0 … 3600","0 … 1024","0 … 100000","0 … 1","0 … 3600","0 … 3600"};
        double[] maximum={3600,1024,100000,1,3600,3600};
        ScrollView scroll=new ScrollView(host);LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);scroll.addView(form);
        EditText[] fields=new EditText[6];
        for(int i=0;i<6;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i])+"  ("+bounds[i]+")");form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|(i==1?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL));
            field.setText(snapshot[i+2]);form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(host);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Contract rules")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double[] next=new double[6];boolean enabled=false;
                for(int i=0;i<next.length;i++){
                    next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                    if(!Double.isFinite(next[i])||next[i]<0||next[i]>maximum[i])throw new NumberFormatException();
                    if(i>0&&next[i]!=0)enabled=true;
                }
                if(next[1]!=Math.floor(next[1])||(next[4]==0)!=(next[5]==0)||next[4]>next[5]||
                    next[0]>0&&next[5]>next[0]||goals==0&&enabled)throw new NumberFormatException();
                org.json.JSONArray a=new org.json.JSONArray().put(snapshot[0]);
                for(double n:next)a.put(n);
                dialog.dismiss();editCommand("map_rules_checked",a.toString());
            }catch(org.json.JSONException|NumberFormatException e){note.setText(tr("Invalid rules (objectives required, check bounds and medal times)"));}
        });
    }

    void clearVegetationDialog(String raw){
        String[] parts=raw.split("\\t",-1);
        if(parts.length!=2||!parts[0].matches("[0-9]{1,20}"))return;
        try{
            int count=Integer.parseInt(parts[1]);if(count<0||count>384)return;
            new AlertDialog.Builder(host).setTitle(tr("Clear vegetation"))
                .setMessage(tr("Remove all plant placements? Undo is available.")+" ("+count+")")
                .setPositiveButton(tr("Apply"),(d,w)->{
                    if(allowed.getAsBoolean())editCommand("map_plants_clear",parts[0]);
                }).setNegativeButton(tr("Cancel"),null).show();
        }catch(NumberFormatException ignored){}
    }

    void waterRegionDialog(String raw){
        String[] rows=raw.split("\\n",-1);
        if(rows.length<1||rows.length>5||!rows[0].matches("[0-9]{1,20}"))return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);
        help.setText(tr("Up to four regions. One line: minimum X, minimum Z, maximum X, maximum Z, water level (m), separated by spaces. Use decimal points. Empty text removes water. Water applies approximate buoyancy and drag to solid collision shapes."));
        form.addView(help);
        EditText regions=new EditText(host);regions.setSingleLine(false);
        regions.setInputType(android.text.InputType.TYPE_CLASS_TEXT|android.text.InputType.TYPE_TEXT_FLAG_MULTI_LINE|android.text.InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS);
        regions.setMinLines(4);
        regions.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(2048)});
        StringBuilder initial=new StringBuilder();
        for(int i=1;i<rows.length;i++){
            if(rows[i].split("\\t",-1).length!=5)return;
            if(i>1)initial.append('\n');
            initial.append(rows[i].replace('\t',' '));
        }
        regions.setText(initial.toString());form.addView(regions);
        TextView note=new TextView(host);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Water regions")).setView(form)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                org.json.JSONArray payload=new org.json.JSONArray().put(rows[0]);
                String input=regions.getText().toString().trim();
                if(!input.isEmpty())for(String row:input.split("\\n",-1)){
                    String line=row.trim();if(line.isEmpty())continue;
                    String[] values=line.split("\\s+");
                    if(values.length!=5||payload.length()>=5)throw new NumberFormatException();
                    org.json.JSONArray region=new org.json.JSONArray();
                    for(String value:values){
                        double n=Double.parseDouble(value);
                        if(!Double.isFinite(n))throw new NumberFormatException();
                        region.put(n);
                    }
                    payload.put(region);
                }
                dialog.dismiss();editCommand("map_water_checked",payload.toString());
            }catch(NumberFormatException|org.json.JSONException ex){note.setText(tr("Invalid water regions"));}
        });
    }

    void terrainRefinementDialog(String raw){
        String[] parts=raw.split("\\t",-1);
        if(parts.length!=4||!parts[0].matches("[0-9]{1,20}"))return;
        try{
            int nx=Integer.parseInt(parts[1]),nz=Integer.parseInt(parts[2]);
            double spacing=Double.parseDouble(parts[3]);
            if(nx<2||nx>33||nz<2||nz>33||!Double.isFinite(spacing)||spacing<0.5||spacing>10)return;
            String summary=nx+" × "+nz+" → "+(2*nx-1)+" × "+(2*nz-1)+"\n"+
                Double.toString(spacing)+" → "+Double.toString(spacing/2)+" m\n\n"+
                tr("Keeps the existing terrain shape and objects. Enables finer sculpting and painting. Uses more memory; edited official maps become custom maps. Undo is available.");
            new AlertDialog.Builder(host).setTitle(tr("Refine terrain grid")).setMessage(summary)
                .setPositiveButton(tr("Apply"),(d,w)->{
                    if(allowed.getAsBoolean())editCommand("map_refine_checked",parts[0]);
                }).setNegativeButton(tr("Cancel"),null).show();
        }catch(NumberFormatException ignored){}
    }

    void mapTransformDialog(String raw){
        EditorUiState.MapTransform model=EditorUiState.MapTransform.parse(raw);
        if(model==null){editorMessage("Invalid map transform");return;}
        clearInput();
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);help.setText(tr(model.mask==8?"Linked object: only copying is available":"Choose a transform, then tap a destination or enter coordinates."));form.addView(help);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Transform selection")+" #"+model.id).setView(scroll).setNegativeButton(tr("Cancel"),null).create();
        for(int i=0;i<4;i++){
            final int mode=i;
            Button action=menuButton(model.label(mode),()->{
                if(!allowed.getAsBoolean()||!model.enabled(mode)){dialog.dismiss();return;}
                dialog.dismiss();editCommand("map_transform_checked",model.payload(mode));
            },false);
            action.setEnabled(model.enabled(mode));form.addView(action,new LinearLayout.LayoutParams(-1,-2));
        }
        dialog.show();
    }

    void mapPlacementCoordinates(boolean brush,Supplier<EditorUiState.MapHud> mapHud){
        if(!allowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        final boolean linkAnchor=!brush&&mapHud.get()!=null&&EditorUiState.MapHud.linkTool(mapHud.get().tool);
        final boolean moving=!brush&&mapHud.get()!=null&&"move_object".equals(mapHud.get().tool);
        final boolean rotating=!brush&&mapHud.get()!=null&&"rotate_object".equals(mapHud.get().tool);
        final boolean scaling=!brush&&mapHud.get()!=null&&"scale_object".equals(mapHud.get().tool);
        final boolean copying=!brush&&mapHud.get()!=null&&"copy_object".equals(mapHud.get().tool);
        TextView help=new TextView(host);help.setText(tr(brush?"Choose a terrain brush first. Set X and Z to apply one stroke.":linkAnchor?"Tap the first body, then set X and Z for a fixed terrain anchor.":moving?"Tap a map object, then set destination X and Z (0.5 m snap).":rotating?"Tap a map object, then set a direction point X and Z (15 degree snap).":scaling?"Tap a map object, then set a radius point X and Z. Mass and center stay fixed.":copying?"Tap a map object, then set copy X and Z. External links are not copied.":"Choose an object or objective tool first. Set X and Z on terrain, then confirm placement."));form.addView(help);
        EditText[] fields=new EditText[2];
        for(int i=0;i<2;i++){
            TextView label=new TextView(host);label.setText(tr(i==0?"X (m)":"Z (m)"));form.addView(label);
            fields[i]=new EditText(host);fields[i].setSingleLine(true);fields[i].setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            EditorUiState.MapHud current=mapHud.get();
            fields[i].setText(!brush&&current!=null&&current.stage!=0?java.math.BigDecimal.valueOf(i==0?current.x:current.z).toPlainString():"0");form.addView(fields[i]);
        }
        TextView note=new TextView(host);form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr(brush?"Brush coordinates":"Placement coordinates")).setView(form).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double x=Double.parseDouble(fields[0].getText().toString().trim()),z=Double.parseDouble(fields[1].getText().toString().trim());
                if(!Double.isFinite(x)||!Double.isFinite(z)||Math.abs(x)>1000||Math.abs(z)>1000)throw new NumberFormatException();
                dialog.dismiss();editCommand(brush?"map_brush_at":"map_stage_at","["+x+","+z+"]");
            }catch(NumberFormatException ex){note.setText(tr("Invalid map placement coordinates"));}
        });
    }

    void mapBridgesDialog(String message,int selectedId){
        SelectionInspector.MapBridges model=SelectionInspector.MapBridges.parse(message);
        if(model==null){editorMessage("Invalid bridge settings");return;}
        clearInput();
        if(selectedId!=0){
            for(SelectionInspector.MapBridges.Item item:model.items)if(item.id==selectedId){mapBridgeSettings(model,item);return;}
            editorMessage("Invalid map selection");return;
        }
        String[] names=new String[model.items.size()];
        for(int i=0;i<names.length;i++){
            SelectionInspector.MapBridges.Item item=model.items.get(i);double[] v=item.values;
            names[i]=(item.has(SelectionInspector.MapBridges.SELECTED)?"● ":"")+tr("Bridge")+" #"+item.id+" · "+
                tr("Bridge segments")+": "+(int)v[6]+" · "+tr("Bridge span (m)")+": "+briefNumber(Double.toString(Math.hypot(v[3]-v[0],v[5]-v[2])));
        }
        AlertDialog.Builder list=new AlertDialog.Builder(host).setTitle(tr("Bridge inspector")).setNegativeButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_bridges_ui",""));
        if(names.length==0)list.setMessage(tr("No bridges"));
        else list.setItems(names,(d,i)->mapBridgeSettings(model,model.items.get(i)));
        list.show();
    }

    private void mapBridgeSettings(SelectionInspector.MapBridges model,SelectionInspector.MapBridges.Item item){
        if(!allowed.getAsBoolean())return;
        String[] labels={"Start X (m)","Start Y (m)","Start Z (m)","End X (m)","End Y (m)","End Z (m)",
            "Bridge segments","Deck width (m)","Deck thickness (m)","Segment mass (kg)","Pin break impulse",
            "Cable height (m)","Cable slack ratio","Cable break impulse"};
        String[] bounds={"−1000 … 1000","−100 … 100","−1000 … 1000","−1000 … 1000","−100 … 100","−1000 … 1000",
            "2 … 32","0.2 … 10","0.1 … 2","0.1 … 100000","> 0","0 … 10","1 … 1.5","> 0"};
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        TextView help=new TextView(host);help.setText(tr("Bridge ends must be level; zero cable height disables cables."));form.addView(help);
        if(item.has(SelectionInspector.MapBridges.REFERENCED)){
            TextView warning=new TextView(host);warning.setText(tr("Referenced bridge: geometry and segment count are locked"));form.addView(warning);
        }
        EditText[] fields=new EditText[14];
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i])+" ("+bounds[i]+")");form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|
                (i==6?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL)|(i<6?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(i==6?Integer.toString((int)item.values[i]):Double.toString(item.values[i]));field.setEnabled(item.editable(i));form.addView(field);fields[i]=field;
        }
        TextView note=new TextView(host);form.addView(note);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Bridge inspector")+" #"+item.id).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNeutralButton(tr("Select on map"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            dialog.dismiss();if(allowed.getAsBoolean())editCommand("map_bridge_select",model.selection(item));
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double[] next=item.values.clone();
                for(int i=0;i<next.length;i++)if(item.editable(i))next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                String payload=model.payload(item,next);dialog.dismiss();editCommand("map_bridge_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid bridge settings"));}
        });
    }

    void mapObjectsDialog(String message,int selectedId){
        SelectionInspector.MapObjects model=SelectionInspector.MapObjects.parse(message);
        if(model==null){editorMessage("Invalid map object settings");return;}
        clearInput();
        if(selectedId!=0){
            for(SelectionInspector.MapObjects.Item item:model.items)if(item.id==selectedId){mapObjectSettings(model,item);return;}
            editorMessage("Invalid map selection");return;
        }
        String[] names=new String[model.items.size()];
        for(int i=0;i<names.length;i++){
            SelectionInspector.MapObjects.Item item=model.items.get(i);
            String kind=item.has(SelectionInspector.MapObjects.TARGET)?"Training target":item.has(SelectionInspector.MapObjects.MOVING)?"Moving platform":SelectionInspector.MapObjects.NAMES[item.kind];
            names[i]=(item.has(SelectionInspector.MapObjects.SELECTED)?"● ":"")+tr(kind)+" #"+item.id+"  ("+
                briefNumber(Double.toString(item.values[0]))+", "+briefNumber(Double.toString(item.values[1]))+", "+briefNumber(Double.toString(item.values[2]))+")";
        }
        AlertDialog.Builder list=new AlertDialog.Builder(host).setTitle(tr("Object inspector")).setNegativeButton(tr("Close"),null)
            .setNeutralButton(tr("Refresh"),(d,w)->editCommand("map_objects_ui",""));
        if(names.length==0)list.setMessage(tr("No map objects"));
        else list.setItems(names,(d,i)->mapObjectSettings(model,model.items.get(i)));
        list.show();
    }

    private void mapObjectSettings(SelectionInspector.MapObjects model,SelectionInspector.MapObjects.Item item){
        if(!allowed.getAsBoolean())return;
        String[] labels={"X (m)","Y (m)","Z (m)","Half extent X (m)","Half extent Y (m)","Half extent Z (m)","Mass (kg)",
            "Travel X (m)","Travel Y (m)","Travel Z (m)","Motion period (s)","Target health","Target points"};
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        if(item.has(SelectionInspector.MapObjects.LINKED)){
            TextView warning=new TextView(host);warning.setText(tr("Linked object: position, size and rotation are locked"));form.addView(warning);
        }
        EditText[] fields=new EditText[13];
        for(int i=0;i<fields.length;i++){
            if(i>=7&&i<=10&&!item.has(SelectionInspector.MapObjects.MOVING)||i>=11&&!item.has(SelectionInspector.MapObjects.TARGET))continue;
            TextView label=new TextView(host);label.setText(tr(labels[i]));form.addView(label);
            EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|
                (i==12?0:android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL)|(i<3||i>=7&&i<=9?android.text.InputType.TYPE_NUMBER_FLAG_SIGNED:0));
            field.setText(Double.toString(item.values[i]));field.setEnabled(item.editable(i));form.addView(field);fields[i]=field;
        }
        EditText[] turns=new EditText[3];
        if(!item.has(SelectionInspector.MapObjects.LINKED)){
            TextView hint=new TextView(host);hint.setText(tr("Relative world-axis rotation: X then Y then Z. Each angle: -180 to 180 degrees."));form.addView(hint);
            String[] axes={"Turn X (deg)","Turn Y (deg)","Turn Z (deg)"};
            for(int i=0;i<turns.length;i++){
                TextView label=new TextView(host);label.setText(tr(axes[i]));form.addView(label);
                EditText angle=new EditText(host);angle.setSingleLine(true);angle.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                angle.setText("0");form.addView(angle);turns[i]=angle;
            }
        }
        TextView note=new TextView(host);form.addView(note);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Object inspector")+" #"+item.id).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNeutralButton(tr("Select on map"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();
        dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->{
            dialog.dismiss();if(allowed.getAsBoolean())editCommand("map_object_select",model.selection(item));
        });
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                double[] next=item.values.clone();
                for(int i=0;i<fields.length;i++)if(fields[i]!=null&&item.editable(i))next[i]=Double.parseDouble(fields[i].getText().toString().trim());
                double[] rotation=new double[3];
                for(int i=0;i<turns.length;i++)if(turns[i]!=null)rotation[i]=Double.parseDouble(turns[i].getText().toString().trim());
                String payload=model.payload(item,next,rotation);dialog.dismiss();editCommand("map_object_checked",payload);
            }catch(IllegalArgumentException ex){note.setText(tr("Invalid map object settings"));}
        });
    }
}
