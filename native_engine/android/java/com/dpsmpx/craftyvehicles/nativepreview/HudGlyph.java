package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

// Original 24-unit monoline symbols, shared by live HUD and preview.
// Each stroke is a polyline; no external assets, font or emoji dependency.
enum HudGlyph {
    GRIP(new int[]{3,5,8,5,8,12,11,15},new int[]{21,5,16,5,16,12,13,15},new int[]{9,20,15,20}),
    SCOPE(new int[]{3,12,5,6,12,3,19,6,21,12,19,18,12,21,5,18,3,12},new int[]{1,12,9,12},new int[]{15,12,22,12},new int[]{12,1,12,8},new int[]{12,16,12,22}),
    EXIT_SCOPE(new int[]{3,12,5,6,12,3,19,6,21,12,19,18,12,21,5,18,3,12},new int[]{5,20,19,4},new int[]{3,12,8,12},new int[]{16,12,21,12}),
    LOCK_TARGET(new int[]{3,9,3,4,8,4},new int[]{16,4,21,4,21,9},new int[]{3,15,3,20,8,20},new int[]{16,20,21,20,21,15},new int[]{8,10,12,14,16,10}),
    UNLOCK_TARGET(new int[]{3,9,3,4,8,4},new int[]{16,4,21,4,21,9},new int[]{3,15,3,20,8,20},new int[]{16,20,21,20,21,15},new int[]{9,9,15,15},new int[]{9,15,15,9}),
    CENTER_AIM(new int[]{3,12,8,12},new int[]{16,12,21,12},new int[]{12,3,12,8},new int[]{12,16,12,21},new int[]{10,10,14,10,14,14,10,14,10,10}),
    TERRAIN_LEVEL(new int[]{3,12,21,12},new int[]{3,17,8,17,12,15,16,17,21,17}),
    BRUSH(new int[]{4,16,15,5,20,10,9,21,4,16},new int[]{3,21,8,21}),
    SPAWN(new int[]{4,20,4,4,18,4,18,12,4,12},new int[]{8,20,18,20,18,16}),
    CHECKPOINT(new int[]{5,21,5,3,19,3,16,8,19,13,5,13}),
    NODE(new int[]{3,12,8,12},new int[]{16,12,21,12},new int[]{8,8,16,8,16,16,8,16,8,8}),
    LINK(new int[]{4,5,9,5,9,10,4,10,4,5},new int[]{15,14,20,14,20,19,15,19,15,14},new int[]{9,10,15,14}),
    ROTATE(new int[]{4,9,4,3,10,3},new int[]{4,3,15,3,21,9,21,15,15,21,9,21,3,15}),
    GRID(new int[]{4,4,20,4,20,20,4,20,4,4},new int[]{4,12,20,12},new int[]{12,4,12,20}),
    LAYER_UP(new int[]{3,16,12,21,21,16},new int[]{12,15,12,3,7,8},new int[]{12,3,17,8}),
    LAYER_DOWN(new int[]{3,8,12,3,21,8},new int[]{12,9,12,21,7,16},new int[]{12,21,17,16}),
    EXPAND(new int[]{3,9,3,3,9,3},new int[]{15,3,21,3,21,9},new int[]{21,15,21,21,15,21},new int[]{9,21,3,21,3,15}),
    COLLAPSE(new int[]{3,3,9,9,9,3},new int[]{21,3,15,9,21,9},new int[]{21,21,15,15,15,21},new int[]{3,21,9,15,3,15}),
    CLOSE(new int[]{5,5,19,19},new int[]{19,5,5,19}),
    MINUS(new int[]{5,12,19,12}),
    PLUS(new int[]{5,12,19,12},new int[]{12,5,12,19}),
    RELOAD(new int[]{19,8,19,3,14,3},new int[]{19,3,21,11,18,18,12,21,5,17,3,11,6,5,12,3}),
    HOOK(new int[]{12,2,12,12,17,12,17,17,12,21,7,17,7,14}),
    WINCH_IN(new int[]{3,12,10,12,6,8},new int[]{10,12,6,16},new int[]{21,12,14,12,18,8},new int[]{14,12,18,16}),
    WINCH_OUT(new int[]{10,12,3,12,7,8},new int[]{3,12,7,16},new int[]{14,12,21,12,17,8},new int[]{21,12,17,16}),
    STOP(new int[]{5,5,19,5,19,19,5,19,5,5}),
    RELEASE(new int[]{12,2,12,8},new int[]{12,12,17,12,17,17,12,21,7,17,7,14}),
    GROUP(new int[]{3,3,10,3,10,10,3,10,3,3},new int[]{14,3,21,3,21,10,14,10,14,3},new int[]{3,14,10,14,10,21,3,21,3,14},new int[]{14,14,21,14,21,21,14,21,14,14}),
    GEAR_UP(new int[]{4,16,12,8,20,16},new int[]{4,8,12,2,20,8}),
    GEAR_DOWN(new int[]{4,8,12,16,20,8},new int[]{4,16,12,22,20,16}),
    LAYOUT(new int[]{12,2,12,22},new int[]{2,12,22,12},new int[]{9,5,12,2,15,5},new int[]{9,19,12,22,15,19},new int[]{5,9,2,12,5,15},new int[]{19,9,22,12,19,15}),
    APPLY(new int[]{4,12,9,17,20,6}),
    MENU(new int[]{4,6,20,6},new int[]{4,12,20,12},new int[]{4,18,20,18}),
    GARAGE(new int[]{3,10,12,3,21,10,21,21,3,21,3,10},new int[]{7,21,7,12,17,12,17,21}),
    PLAY(new int[]{7,4,20,12,7,20,7,4}),
    VEHICLE(new int[]{3,16,3,10,6,10,8,6,16,6,19,10,21,10,21,16,3,16},new int[]{6,16,6,20,9,20,9,16},new int[]{15,16,15,20,18,20,18,16}),
    CAMERA(new int[]{3,7,8,7,10,4,14,4,16,7,21,7,21,20,3,20,3,7},new int[]{12,9,16,13,12,17,8,13,12,9}),
    INFO(new int[]{12,2,19,5,22,12,19,19,12,22,5,19,2,12,5,5,12,2},new int[]{12,10,12,17},new int[]{12,6,12,7}),
    LEFT(new int[]{19,12,5,12,11,6},new int[]{5,12,11,18}),
    RIGHT(new int[]{5,12,19,12,13,6},new int[]{19,12,13,18}),
    DRIVE(new int[]{5,10,12,3,19,10},new int[]{5,18,12,11,19,18}),
    REVERSE(new int[]{5,6,12,13,19,6},new int[]{5,14,12,21,19,14}),
    BRAKE(new int[]{7,4,17,4,21,8,21,16,17,20,7,20,3,16,3,8,7,4},new int[]{8,8,16,8,16,16,8,16,8,8}),
    EQUIPMENT(new int[]{3,8,21,8,21,20,3,20,3,8},new int[]{8,8,8,4,16,4,16,8},new int[]{3,13,21,13},new int[]{10,12,14,12,14,15,10,15,10,12}),
    FIRE(new int[]{12,2,12,7},new int[]{12,17,12,22},new int[]{2,12,7,12},new int[]{17,12,22,12},new int[]{12,7,17,12,12,17,7,12,12,7}),
    FLEET(new int[]{3,5,15,5,15,12,3,12,3,5},new int[]{9,15,21,15,21,21,9,21,9,15},new int[]{6,12,6,14},new int[]{12,12,12,14}),
    ACTIONS(new int[]{4,12,6,12},new int[]{11,12,13,12},new int[]{18,12,20,12}),
    PARTS(new int[]{12,3,21,8,21,17,12,22,3,17,3,8,12,3},new int[]{3,8,12,13,21,8},new int[]{12,13,12,22}),
    TOOLS(new int[]{4,20,3,17,11,9,11,5,15,3,14,7,17,10,21,9,19,13,15,13,7,21,4,20}),
    SELECTION(new int[]{3,8,3,3,8,3},new int[]{16,3,21,3,21,8},new int[]{21,16,21,21,16,21},new int[]{8,21,3,21,3,16},new int[]{8,8,16,8,16,16,8,16,8,8}),
    PROPERTIES(new int[]{4,5,20,5},new int[]{4,12,20,12},new int[]{4,19,20,19},new int[]{9,3,9,7},new int[]{15,10,15,14},new int[]{8,17,8,21}),
    WORKSPACE(new int[]{3,6,10,6,12,9,21,9,21,20,3,20,3,6}),
    MAP(new int[]{3,5,9,3,15,5,21,3,21,19,15,21,9,19,3,21,3,5},new int[]{9,3,9,19},new int[]{15,5,15,21}),
    TRANSFORM(new int[]{12,3,12,21},new int[]{3,12,21,12},new int[]{9,6,12,3,15,6},new int[]{9,18,12,21,15,18},new int[]{6,9,3,12,6,15},new int[]{18,9,21,12,18,15}),
    COORDINATES(new int[]{4,4,4,20,20,20},new int[]{4,20,17,7,17,13},new int[]{17,7,11,7},new int[]{4,4,1,7},new int[]{4,4,7,7},new int[]{20,20,17,17}),
    UNDO(new int[]{10,4,4,10,10,16},new int[]{4,10,15,10,19,13,19,18}),
    REDO(new int[]{14,4,20,10,14,16},new int[]{20,10,9,10,5,13,5,18});

    final int[][] strokes;
    HudGlyph(int[]... strokes){this.strokes=strokes;}
    static HudGlyph forKey(String key){
        switch(key){
            case "Equipment pages":return GROUP;
            case "Previous equipment page":case "Aim left":return LEFT;
            case "Next equipment page":case "Aim right":return RIGHT;
            case "Center aim":return CENTER_AIM;
            case "Close on cargo":return GRIP;
            case "Minimum":return MINUS;
            case "Middle":return TERRAIN_LEVEL;
            case "Maximum":return PLUS;
            case "Hold position":return STOP;
            case "Move tool left":return LEFT;
            case "Move tool right":return RIGHT;
            case "Raise terrain":return LAYER_UP;
            case "Lower terrain":return LAYER_DOWN;
            case "Level terrain":return TERRAIN_LEVEL;
            case "Surface brush":return BRUSH;
            case "Toggle terrain grid":return GRID;
            case "Fit map":return EXPAND;
            case "Vehicle spawn":return SPAWN;
            case "Checkpoint":return CHECKPOINT;
            case "Select":return SELECTION;
            case "Node / face port":return NODE;
            case "New connection":return LINK;
            case "Placement settings":return PROPERTIES;
            case "Rotate placement":return ROTATE;
            case "Toggle construction grid":return GRID;
            case "Construction layer up":return LAYER_UP;
            case "Construction layer down":return LAYER_DOWN;
            case "Expand parts catalog":return EXPAND;
            case "Collapse parts catalog":return COLLAPSE;
            case "Close parts catalog":return CLOSE;
            case "Decrease selected control size":return MINUS;
            case "Increase selected control size":return PLUS;
            case "Reload selected group":return RELOAD;
            case "Group 1":case "Group 2":case "Group 3":case "Group 4":return GROUP;
            case "Gear +":return GEAR_UP;
            case "Gear -":return GEAR_DOWN;
            case "Attach nearest cargo":return HOOK;
            case "Reel in 1 m":return WINCH_IN;
            case "Pay out 1 m":return WINCH_OUT;
            case "Stop":return STOP;
            case "Release cargo":return RELEASE;
            case "Edit control layout":return LAYOUT;
            case "Apply control layout":return APPLY;
            case "Menu":return MENU;
            case "Garage":return GARAGE;
            case "Start run":return PLAY;
            case "Vehicle editor":return VEHICLE;
            case "Camera":return CAMERA;
            case "Details":return INFO;
            case "LEFT":return LEFT;
            case "RIGHT":return RIGHT;
            case "DRIVE":return DRIVE;
            case "REV":return REVERSE;
            case "BRAKE":return BRAKE;
            case "Equipment":return EQUIPMENT;
            case "Fire pulse":return FIRE;
            case "Gunner sight":return SCOPE;
            case "Exit scope":return EXIT_SCOPE;
            case "Lock target":return LOCK_TARGET;
            case "Release target":return UNLOCK_TARGET;
            case "Aim with camera":return CAMERA;
            case "Use manual aim":return ROTATE;
            case "Fleet":return FLEET;
            case "Game actions":return ACTIONS;
            case "Parts":return PARTS;
            case "Tools":return TOOLS;
            case "Selection":return SELECTION;
            case "Properties":return PROPERTIES;
            case "Workspace":return WORKSPACE;
            case "Map studio":return MAP;
            case "Transform":return TRANSFORM;
            case "Placement coordinates":return COORDINATES;
            case "Undo":return UNDO;
            case "Redo":return REDO;
            default:return null; // ambiguous/destructive actions retain text
        }
    }
    static final int TARGET_DP=48,GAP_DP=2,HEADER_STACK_DP=360;
    static int occupiedDp(int count){return Math.max(0,count)*(TARGET_DP+2*GAP_DP);}
    static boolean stackHeader(int safeWidthDp){return safeWidthDp<HEADER_STACK_DP;}
}
