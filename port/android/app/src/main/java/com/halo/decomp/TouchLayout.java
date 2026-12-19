package com.halo.decomp;

import java.io.IOException;
import java.io.StringReader;
import java.io.StringWriter;
import java.util.ArrayList;
import java.util.Properties;

/**
 * The touch controls' layout (TouchControls): each control's kind, place,
 * size and whether it shows, with the settings that go with them, in the
 * overlay's logical units. Places are kept for the display the layout is
 * on and saved on a 960 x 540 grid, so a layout moves between displays of
 * other shapes. A layout file is Java properties text (version 5; 1 to 4
 * are still read).
 */
final class TouchLayout {
    /**
     * the kinds of control: a button of TouchControls's list, by index. CHAT
     * is the D-pad's Up, which opens the text chat; its Down, Left and Right
     * follow the profile's actions unless the player chooses their visibility
     */
    static final int CHAT = 12;
    static final int DPAD_FIRST = 13;
    static final int DPAD_LAST = 15;
    static final int LEFT = 16;
    static final int FIRE_LEFT = 17;
    static final int GUIDE = 18;
    static final int TALK = 19;
    /**
     * BASE_COUNT types of control, one of each in a new layout, at its type's index. A layout saved
     * before the Guide and Talk has the first OLD_COUNT there: they are added to it when it is read.
     */
    static final int BASE_COUNT = 20;
    static final int OLD_COUNT = 18;
    static final int MAX_CONTROLS = 64;
    static final float MIN_SIZE = 0.5f;
    static final float MAX_SIZE = 2f;
    static final float MIN_OPACITY = 0.05f;
    static final float MAX_OPACITY = 1f;
    static final float MIN_SENSITIVITY = 0.25f;
    static final float MAX_SENSITIVITY = 4f;
    /** the Options button's radius, before a finger's width (minimumRadius) */
    static final float OPTIONS_RADIUS = 34;
    /**
     * the largest minimum radius: a finger's width is capped here on a small,
     * dense display, where the D-pad's buttons (69 apart) would overlap
     */
    static final float MAX_MINIMUM_RADIUS = 34;

    /** the saved grid */
    private static final float GRID_WIDTH = 960;
    private static final float GRID_HEIGHT = 540;
    private static final int VERSION = 5;
    private static final int MAX_FILE_LENGTH = 65536;

    /**
     * each kind's default place on the grid, and its radius. The Guide sits in the top row with Back
     * and Pause; Talk (push to talk, held) above the d-pad, under the left thumb.
     */
    private static final float[][] DEFAULTS = {
        {856, 447}, {913, 377}, {794, 377}, {850, 312}, {915, 239}, {802, 239},
        {236, 449}, {691, 449}, {360, 490}, {438, 490}, {570, 36}, {390, 36},
        {100, 237}, {100, 335}, {51, 286}, {149, 286}, {115, 440}, {255, 239},
        {650, 36}, {100, 160}
    };
    private static final float[] RADII = {
        36, 32, 34, 32, 39, 35, 32, 32, 27, 29, 28, 28, 25, 25, 25, 25, 64, 39, 28, 28
    };
    /**
     * ChupathingyCE's layout for a small, wide screen (a 5.5 inch 960x480 Echo Show 5): the
     * controls in pixels of that screen, listed in the full layout's y of 540 (y * 1.125) so the
     * same scaling applies. The d-pad and the second Fire are hidden; the rest are larger where it
     * matters (the stick, Fire, Jump) and put in the lower corners, leaving the middle and the top
     * free for swipe aiming.
     */
    private static final float[][] COMPACT_DEFAULTS = {
        {790, 456}, {900, 467}, {690, 473}, {900, 191}, {880, 315}, {770, 321},
        {255, 338}, {245, 456}, {380, 495}, {580, 495}, {560, 38}, {400, 38},
        {100, 237}, {100, 335}, {51, 286}, {149, 286}, {110, 411}, {255, 239},
        {640, 38}, {100, 250}
    };
    private static final float[] COMPACT_RADII = {
        42, 38, 36, 34, 54, 40, 34, 34, 30, 30, 28, 28, 25, 25, 25, 25, 62, 39, 28, 30
    };
    private static final boolean[] COMPACT_SHOWN = {
        true, true, true, true, true, true, true, true, true, true, true, true,
        false, false, false, false, true, false, true, true
    };

    private static final class Control {
        final int type;
        float x;
        float y;
        boolean shown;
        boolean followsBinding;
        float size = 1f;

        Control(int type, float x, float y) {
            this.type = type;
            this.x = x;
            this.y = y;
            followsBinding = isDpad(type);
            shown = !followsBinding;
        }
    }

    /** a layout and the sensitivity saved with it */
    static final class Configuration {
        final TouchLayout layout;
        final float sensitivity;

        Configuration(TouchLayout layout, float sensitivity) {
            this.layout = layout;
            this.sensitivity = sensitivity;
        }
    }

    private final ArrayList<Control> controls = new ArrayList<>();
    // The profile can change after loading the layout, or stay active across Reset.
    private final boolean[] dpadBound = new boolean[BASE_COUNT];
    private float width = GRID_WIDTH;
    private float height = GRID_HEIGHT;
    /** the smallest radius a control is drawn and touched at, in logical units */
    private float minimumRadius;

    boolean rumbleEnabled = true;
    boolean gyroscopeEnabled = false;
    /** how solid the controls are drawn, MIN_OPACITY..MAX_OPACITY */
    float opacity = 1f;
    /** the move stick goes where the thumb lands in the lower left, not at its place */
    boolean floatingStick = false;
    /** a finger that holds a button also aims when it swipes */
    boolean buttonsAim = true;
    /** where the Options button is, in logical units; NaN until it is dragged (TouchControls then places it) */
    private float optionsX = Float.NaN;
    private float optionsY = Float.NaN;
    /** the display is a circle (a watch): every control, and a dragged Options, is kept inside it */
    private boolean round;
    /** ChupathingyCE's compact layout's sizes and defaults (COMPACT_DEFAULTS) */
    private final boolean compact;

    TouchLayout() {
        this(false);
    }

    TouchLayout(boolean compact) {
        this.compact = compact;
        resetDefaults();
    }

    /** places the layout on a display of this size, in logical units */
    void bounds(float width, float height) {
        if (!Float.isFinite(width) || !Float.isFinite(height) || width <= 0 || height <= 0)
            throw new IllegalArgumentException("Invalid display dimensions");
        for (Control control : controls) {
            control.x *= width / this.width;
            control.y *= height / this.height;
        }
        optionsX *= width / this.width;
        optionsY *= height / this.height;
        this.width = width;
        this.height = height;
        keepAllInside();
    }

    /**
     * the smallest radius, in logical units, at which a control is drawn and
     * touched (a finger's width, whatever the display's density), at most
     * MAX_MINIMUM_RADIUS
     */
    void setMinimumRadius(float radius) {
        minimumRadius = Float.isFinite(radius) && radius > 0 ? Math.min(radius, MAX_MINIMUM_RADIUS) : 0;
        keepAllInside();
    }

    /**
     * a round display (a watch's, Configuration.isScreenRound): the controls
     * move in from the corners the circle cuts off, toward its centre
     */
    void setRound(boolean round) {
        this.round = round;
        keepAllInside();
    }

    int size() {
        return controls.size();
    }

    int type(int control) {
        return controls.get(control).type;
    }

    float x(int control) {
        return controls.get(control).x;
    }

    float y(int control) {
        return controls.get(control).y;
    }

    float savedX(int control) {
        return x(control) * GRID_WIDTH / width;
    }

    float savedY(int control) {
        return y(control) * GRID_HEIGHT / height;
    }

    float radius(int control) {
        return Math.max((compact ? COMPACT_RADII : RADII)[type(control)] * sizeScale(control), minimumRadius);
    }

    float sizeScale(int control) {
        return controls.get(control).size;
    }

    void setSize(int control, float size) {
        if (!Float.isFinite(size) || size < MIN_SIZE || size > MAX_SIZE)
            throw new IllegalArgumentException("Button size must be between 50% and 200%");
        controls.get(control).size = size;
        move(control, x(control), y(control));
    }

    boolean shown(int control) {
        Control button = controls.get(control);
        return button.followsBinding ? dpadBound[button.type] : button.shown;
    }

    void setDpadBound(int type, boolean bound) {
        dpadBound[type] = bound;
    }

    void setShown(int control, boolean shown) {
        Control button = controls.get(control);
        button.followsBinding = false;
        button.shown = shown;
    }

    private static boolean isDpad(int type) {
        return type >= DPAD_FIRST && type <= DPAD_LAST;
    }

    /** whether the player asked for extra directions, including copies */
    boolean dpadShown() {
        for (Control control : controls) {
            if (isDpad(control.type) && control.shown)
                return true;
        }
        return false;
    }

    /** turning the group off restores bound actions and hides extra copies */
    void setDpadShown(boolean shown) {
        for (int i = 0; i < size(); i++) {
            Control button = controls.get(i);
            if (!isDpad(button.type))
                continue;
            if (shown && i < BASE_COUNT)
                setShown(i, true);
            else if (!shown && button.shown) {
                button.shown = false;
                button.followsBinding = i < BASE_COUNT;
            }
        }
    }

    /**
     * a layout saved while the D-pad showed by default (before version 5)
     * hides it, unless the player placed, sized or copied one of its buttons
     */
    private void hideUntouchedDpad() {
        for (int i = 0; i < size(); i++) {
            if (!isDpad(type(i)))
                continue;
            if (i >= BASE_COUNT || sizeScale(i) != 1f || Math.abs(x(i) - DEFAULTS[i][0]) > 0.5f
                    || Math.abs(y(i) - DEFAULTS[i][1]) > 0.5f)
                return;
        }
        setDpadShown(false);
    }

    void setOpacity(float opacity) {
        if (!validOpacity(opacity))
            throw new IllegalArgumentException("Opacity must be between 5% and 100%");
        this.opacity = opacity;
    }

    /** the default controls, at their default places, sizes and visibility */
    void resetDefaults() {
        optionsX = optionsY = Float.NaN;
        controls.clear();
        float[][] defaults = compact ? COMPACT_DEFAULTS : DEFAULTS;
        for (int i = 0; i < defaults.length; i++) {
            Control control = new Control(i, defaults[i][0] * width / GRID_WIDTH, defaults[i][1] * height / GRID_HEIGHT);
            if (compact)
                control.shown = COMPACT_SHOWN[i];
            controls.add(control);
        }
        keepAllInside();
    }

    /** whether a control is a copy of one before it */
    boolean isCopy(int control) {
        for (int i = 0; i < control; i++)
            if (type(i) == type(control)) return true;
        return false;
    }
    /** adds a copy of a control beside it; -1 if there may be no more (or it is the stick) */
    int duplicate(int source) {
        if (size() >= MAX_CONTROLS || type(source) == LEFT)
            return -1;
        float offset = radius(source) * 2 + 12;
        Control added = new Control(type(source), x(source) + offset, y(source));
        added.size = sizeScale(source);
        controls.add(added);
        int index = size() - 1;
        setShown(index, true);
        // where there is no room to the right, the copy goes to the left
        if (added.x > width - radius(index))
            added.x = x(source) - offset;
        move(index, added.x, added.y);
        return index;
    }

    /** shows a hidden control of this kind, or else adds a copy; -1 if neither can be */
    int add(int type) {
        if (type < 0 || type >= BASE_COUNT)
            return -1;
        for (int i = 0; i < size(); i++) {
            if (type(i) == type && !shown(i)) {
                setShown(i, true);
                return i;
            }
        }
        return duplicate(type);
    }

    boolean optionsMoved() {
        return !Float.isNaN(optionsX);
    }

    float optionsX() {
        return optionsX;
    }

    float optionsY() {
        return optionsY;
    }

    float optionsRadius() {
        return Math.max(OPTIONS_RADIUS, minimumRadius);
    }

    /** places the Options button, kept whole on the display (and inside a round one's circle) */
    void moveOptions(float x, float y) {
        if (!Float.isFinite(x) || !Float.isFinite(y))
            return;
        float radius = optionsRadius();
        x = Math.max(radius, Math.min(width - radius, x));
        y = Math.max(radius, Math.min(height - radius, y));
        float pull = roundPull(x, y, radius);
        if (pull < 1) {
            x = width / 2 + (x - width / 2) * pull;
            y = height / 2 + (y - height / 2) * pull;
        }
        optionsX = x;
        optionsY = y;
    }

    /** moves a control, keeping all of it on the display */
    void move(int control, float x, float y) {
        if (!Float.isFinite(x) || !Float.isFinite(y))
            return;
        float radius = radius(control);
        x = Math.max(radius, Math.min(width - radius, x));
        y = Math.max(radius, Math.min(height - radius, y));
        float pull = roundPull(x, y, radius);
        if (pull < 1) {
            x = width / 2 + (x - width / 2) * pull;
            y = height / 2 + (y - height / 2) * pull;
        }
        controls.get(control).x = x;
        controls.get(control).y = y;
    }

    /**
     * on a round display, how far toward its centre a place (with a control
     * of this radius) is pulled to keep all of the control inside the
     * circle: the fraction of its distance from the centre kept, 1 if none
     */
    private float roundPull(float x, float y, float radius) {
        if (!round)
            return 1;
        float dx = x - width / 2;
        float dy = y - height / 2;
        float distance = (float) Math.sqrt(dx * dx + dy * dy);
        float limit = Math.min(width, height) / 2 - radius;
        return limit > 0 && distance > limit ? limit / distance : 1;
    }

    /** puts a control at a saved place on the grid, if it is a valid one */
    void restore(int control, float x, float y) {
        if (Float.isFinite(x) && Float.isFinite(y) && x >= 0 && x <= GRID_WIDTH && y >= 0 && y <= GRID_HEIGHT) {
            controls.get(control).x = x;
            controls.get(control).y = y;
        }
    }

    private void keepAllInside() {
        for (int i = 0; i < size(); i++)
            move(i, x(i), y(i));
        if (optionsMoved())
            moveOptions(optionsX, optionsY);
    }

    /** the layout as a layout file's text, with the look sensitivity */
    String exportConfiguration(float sensitivity) {
        if (!validSensitivity(sensitivity))
            throw new IllegalArgumentException("Invalid sensitivity");
        Properties values = new Properties();
        values.setProperty("format", "halo-touch-layout");
        values.setProperty("version", Integer.toString(VERSION));
        values.setProperty("rumble", Boolean.toString(rumbleEnabled));
        values.setProperty("gyroscope", Boolean.toString(gyroscopeEnabled));
        values.setProperty("opacity", Float.toString(opacity));
        values.setProperty("floating-stick", Boolean.toString(floatingStick));
        values.setProperty("buttons-aim", Boolean.toString(buttonsAim));
        if (optionsMoved()) {
            values.setProperty("options.x", Float.toString(optionsX * GRID_WIDTH / width));
            values.setProperty("options.y", Float.toString(optionsY * GRID_HEIGHT / height));
        }
        values.setProperty("count", Integer.toString(size()));
        values.setProperty("sensitivity", Float.toString(sensitivity));
        for (int i = 0; i < size(); i++) {
            String key = "control." + i + ".";
            values.setProperty(key + "type", Integer.toString(type(i)));
            values.setProperty(key + "x", Float.toString(savedX(i)));
            values.setProperty(key + "y", Float.toString(savedY(i)));
            Control control = controls.get(i);
            values.setProperty(key + "visible", Boolean.toString(control.shown));
            if (control.followsBinding)
                values.setProperty(key + "follow-binding", "true");
            values.setProperty(key + "size", Float.toString(sizeScale(i)));
        }
        StringWriter text = new StringWriter();
        try {
            values.store(text, "Halo Android touch layout");
        } catch (IOException e) {
            throw new IllegalStateException(e);
        }
        return text.toString();
    }

    /** reads a layout file's text; throws IllegalArgumentException for anything not valid */
    static Configuration importConfiguration(String text) {
        return importConfiguration(text, false);
    }

    /** ... with the compact layout's sizes and defaults when compact (TouchControls' compactLayoutWanted) */
    static Configuration importConfiguration(String text, boolean compact) {
        if (text == null || text.length() > MAX_FILE_LENGTH)
            throw new IllegalArgumentException("Invalid layout file");
        Properties values = new Properties();
        try {
            values.load(new StringReader(text));
            int version = readVersion(values);
            int count = Integer.parseInt(values.getProperty("count"));
            float sensitivity = Float.parseFloat(values.getProperty("sensitivity"));
            if (count < OLD_COUNT || count > MAX_CONTROLS || !validSensitivity(sensitivity))
                throw new IllegalArgumentException("Invalid layout settings");
            TouchLayout layout = new TouchLayout(compact);
            layout.controls.clear();
            if (version >= 2) {
                layout.rumbleEnabled = readBoolean(values, "rumble");
                layout.gyroscopeEnabled = readBoolean(values, "gyroscope");
            }
            if (version >= 3) {
                float opacity = Float.parseFloat(values.getProperty("opacity"));
                if (!validOpacity(opacity))
                    throw new IllegalArgumentException("Invalid opacity");
                layout.opacity = opacity;
                layout.floatingStick = readBoolean(values, "floating-stick");
            }
            if (version >= 4) {
                layout.buttonsAim = readBoolean(values, "buttons-aim");
                // (no place: Options where it always was)
                String x = values.getProperty("options.x");
                String y = values.getProperty("options.y");
                if (x != null || y != null) {
                    float optionsX = Float.parseFloat(x);
                    float optionsY = Float.parseFloat(y);
                    if (!validPlace(optionsX, optionsY))
                        throw new IllegalArgumentException("Invalid Options place");
                    layout.optionsX = optionsX;
                    layout.optionsY = optionsY;
                }
            }
            for (int i = 0; i < count; i++)
                layout.controls.add(readControl(values, i, version));
            layout.addMissingTypes();
            if (version < 5)
                layout.hideUntouchedDpad();
            return new Configuration(layout, sensitivity);
        } catch (IOException | NullPointerException e) {
            throw new IllegalArgumentException("Incomplete layout file", e);
        }
    }

    private static int readVersion(Properties values) {
        if (!"halo-touch-layout".equals(values.getProperty("format")))
            throw new IllegalArgumentException("Unsupported layout file");
        String version = values.getProperty("version");
        for (int known = 1; known <= VERSION; known++) {
            if (Integer.toString(known).equals(version))
                return known;
        }
        throw new IllegalArgumentException("Unsupported layout file");
    }

    private static Control readControl(Properties values, int index, int version) {
        String key = "control." + index + ".";
        int type = Integer.parseInt(values.getProperty(key + "type"));
        float x = Float.parseFloat(values.getProperty(key + "x"));
        float y = Float.parseFloat(values.getProperty(key + "y"));
        String shown = values.getProperty(key + "visible");
        float size = version >= 2 ? Float.parseFloat(values.getProperty(key + "size")) : 1f;
        boolean validType = type >= 0 && type < BASE_COUNT && (index < OLD_COUNT ? type == index : type != LEFT);
        boolean validPlace = validPlace(x, y);
        boolean validSize = Float.isFinite(size) && size >= MIN_SIZE && size <= MAX_SIZE;
        if (!validType || !validPlace || !validSize || !("true".equals(shown) || "false".equals(shown)))
            throw new IllegalArgumentException("Invalid control in layout file");
        Control control = new Control(type, x, y);
        control.shown = Boolean.parseBoolean(shown);
        control.followsBinding = version >= 5 && index < BASE_COUNT && isDpad(type) && !control.shown
            && values.containsKey(key + "follow-binding") && readBoolean(values, key + "follow-binding");
        control.size = size;
        return control;
    }

    /** a layout saved before a type of control was added: that control, where a new layout has it */
    private void addMissingTypes() {
        float[][] defaults = compact ? COMPACT_DEFAULTS : DEFAULTS;
        for (int type = OLD_COUNT; type < BASE_COUNT && size() < MAX_CONTROLS; type++) {
            boolean found = false;
            for (int i = 0; i < size() && !found; i++) found = type(i) == type;
            if (found) continue;
            Control control = new Control(type, defaults[type][0]*width/960, defaults[type][1]*height/540);
            if (compact) control.shown = COMPACT_SHOWN[type];
            controls.add(control);
        }
    }

    private static boolean readBoolean(Properties values, String key) {
        String value = values.getProperty(key);
        if (!("true".equals(value) || "false".equals(value)))
            throw new IllegalArgumentException("Invalid " + key + " option");
        return Boolean.parseBoolean(value);
    }

    /** a place on the saved grid */
    private static boolean validPlace(float x, float y) {
        return Float.isFinite(x) && Float.isFinite(y) && x >= 0 && x <= GRID_WIDTH && y >= 0 && y <= GRID_HEIGHT;
    }

    static boolean validSensitivity(float value) {
        return Float.isFinite(value) && value >= MIN_SENSITIVITY && value <= MAX_SENSITIVITY;
    }

    static boolean validOpacity(float value) {
        return Float.isFinite(value) && value >= MIN_OPACITY && value <= MAX_OPACITY;
    }
}
