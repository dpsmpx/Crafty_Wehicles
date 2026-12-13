package com.dpsmpx.craftyvehicles.nativepreview;

import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;

// Platform event interpretation, independent of lifecycle and GL dispatch.
final class AndroidInputRules {
    private AndroidInputRules() {}
    static final String[] ACTION_NAMES={"Turn left","Turn right","Forward","Reverse","Brake","Fire pulse","Reload pulse","Shift up","Shift down","Equipment menu","Pulse group menu","Zoom in","Zoom out"};
    static final int[] KEY_CHOICES={
        KeyEvent.KEYCODE_A,KeyEvent.KEYCODE_B,KeyEvent.KEYCODE_C,KeyEvent.KEYCODE_D,KeyEvent.KEYCODE_E,KeyEvent.KEYCODE_F,KeyEvent.KEYCODE_G,KeyEvent.KEYCODE_H,KeyEvent.KEYCODE_I,KeyEvent.KEYCODE_J,KeyEvent.KEYCODE_K,KeyEvent.KEYCODE_L,KeyEvent.KEYCODE_M,KeyEvent.KEYCODE_N,KeyEvent.KEYCODE_O,KeyEvent.KEYCODE_P,KeyEvent.KEYCODE_Q,KeyEvent.KEYCODE_R,KeyEvent.KEYCODE_S,KeyEvent.KEYCODE_T,KeyEvent.KEYCODE_U,KeyEvent.KEYCODE_V,KeyEvent.KEYCODE_W,KeyEvent.KEYCODE_X,KeyEvent.KEYCODE_Y,KeyEvent.KEYCODE_Z,
        KeyEvent.KEYCODE_DPAD_LEFT,KeyEvent.KEYCODE_DPAD_RIGHT,KeyEvent.KEYCODE_DPAD_UP,KeyEvent.KEYCODE_DPAD_DOWN,KeyEvent.KEYCODE_SPACE,KeyEvent.KEYCODE_PLUS,KeyEvent.KEYCODE_MINUS,KeyEvent.KEYCODE_PAGE_UP,KeyEvent.KEYCODE_PAGE_DOWN};
    static final int[] PAD_CHOICES={KeyEvent.KEYCODE_BUTTON_A,KeyEvent.KEYCODE_BUTTON_B,KeyEvent.KEYCODE_BUTTON_X,KeyEvent.KEYCODE_BUTTON_Y,KeyEvent.KEYCODE_BUTTON_L1,KeyEvent.KEYCODE_BUTTON_R1,KeyEvent.KEYCODE_BUTTON_L2,KeyEvent.KEYCODE_BUTTON_R2,KeyEvent.KEYCODE_BUTTON_THUMBL,KeyEvent.KEYCODE_BUTTON_THUMBR,KeyEvent.KEYCODE_BUTTON_START,KeyEvent.KEYCODE_BUTTON_SELECT,KeyEvent.KEYCODE_DPAD_LEFT,KeyEvent.KEYCODE_DPAD_RIGHT,KeyEvent.KEYCODE_DPAD_UP,KeyEvent.KEYCODE_DPAD_DOWN};
    static KeyBindings keyboard(){return new KeyBindings(new int[]{KeyEvent.KEYCODE_A,KeyEvent.KEYCODE_D,KeyEvent.KEYCODE_W,KeyEvent.KEYCODE_S,KeyEvent.KEYCODE_SPACE,KeyEvent.KEYCODE_F,KeyEvent.KEYCODE_R,KeyEvent.KEYCODE_E,KeyEvent.KEYCODE_Q,KeyEvent.KEYCODE_T,KeyEvent.KEYCODE_G,KeyEvent.KEYCODE_PLUS,KeyEvent.KEYCODE_MINUS},KEY_CHOICES);}
    static KeyBindings gamepad(){return new KeyBindings(new int[]{KeyEvent.KEYCODE_DPAD_LEFT,KeyEvent.KEYCODE_DPAD_RIGHT,KeyEvent.KEYCODE_DPAD_UP,KeyEvent.KEYCODE_DPAD_DOWN,KeyEvent.KEYCODE_BUTTON_A,KeyEvent.KEYCODE_BUTTON_X,KeyEvent.KEYCODE_BUTTON_Y,KeyEvent.KEYCODE_BUTTON_R1,KeyEvent.KEYCODE_BUTTON_L1,KeyEvent.KEYCODE_BUTTON_B,KeyEvent.KEYCODE_BUTTON_SELECT,KeyEvent.KEYCODE_BUTTON_THUMBR,KeyEvent.KEYCODE_BUTTON_THUMBL},PAD_CHOICES);}
    static boolean padKey(KeyEvent event){return (event.getSource()&InputDevice.SOURCE_GAMEPAD)==InputDevice.SOURCE_GAMEPAD||(event.getSource()&InputDevice.SOURCE_JOYSTICK)==InputDevice.SOURCE_JOYSTICK;}
    static int drivingAction(int action){
        switch(action){
            case KeyBindings.LEFT:return ControlState.LEFT;case KeyBindings.RIGHT:return ControlState.RIGHT;
            case KeyBindings.FORWARD:return ControlState.DRIVE;case KeyBindings.REVERSE:return ControlState.REVERSE;
            case KeyBindings.BRAKE:return ControlState.BRAKE;default:return 0;
        }
    }
    static String editorShortcut(KeyEvent event){
        int key=event.getKeyCode();
        if(event.isCtrlPressed())return key==KeyEvent.KEYCODE_Z?(event.isShiftPressed()?"redo":"undo"):key==KeyEvent.KEYCODE_Y?"redo":null;
        if(!event.hasNoModifiers())return null;
        switch(key){
            case KeyEvent.KEYCODE_R:return "rotate";case KeyEvent.KEYCODE_G:return "grid";
            case KeyEvent.KEYCODE_PAGE_UP:return "layer_up";case KeyEvent.KEYCODE_PAGE_DOWN:return "layer_down";
            case KeyEvent.KEYCODE_FORWARD_DEL:return "erase";default:return null;
        }
    }
    static InputDevice.MotionRange axisRange(MotionEvent event,int axis){
        InputDevice device=event.getDevice();
        return device==null?null:device.getMotionRange(axis,event.getSource());
    }
    static boolean centeredAxis(MotionEvent event,int axis){
        InputDevice.MotionRange range=axisRange(event,axis);
        return range!=null&&AxisProfile.centered(range.getMin(),range.getMax());
    }
    static float axis(MotionEvent event,int axis,boolean pedal,boolean signed){
        InputDevice.MotionRange range=axisRange(event,axis);
        return range==null?0:AxisProfile.normalize(event.getAxisValue(axis),range.getMin(),range.getMax(),range.getFlat(),pedal,signed);
    }
    static float axis(MotionEvent event,int axis){return axis(event,axis,false,false);}
}
