/* The permission prompt in XP's look (permission.c has the rest).
 *
 * The dialog is our own layout with the banner of XP's "Enter Network
 * Password" (credui.dll's bitmap 1101), Luna's frame, buttons and fields, and
 * Tahoma. Its title and its shield are ours (LunaticOS: upstream shows XP's
 * padlock, shell32.dll's icon at index 47, there). */
#include "luna.h"
#include "permission.h"

#include <math.h>
#include <string.h>

#define THEME "themes/Luna/luna.msstyles"
#define CREDUI "credui/credui.dll"
#define BANNER 1101   /* credui's bitmap of keys, 320x60 */

/* Rectangles at 96 DPI, from the frame's top left corner. */
enum { R_BANNER, R_TITLE, R_ICON, R_HEADING, R_MESSAGE, R_PROGRAM_LABEL, R_PROGRAM, R_ACTION_LABEL, R_ACTION,
       R_USER_LABEL, R_USER, R_DROP, R_PASSWORD_LABEL, R_PASSWORD, R_ERROR, R_OK, R_CANCEL, R_COUNT };
static const Rect RECTS[R_COUNT] = {
    [R_BANNER] = {3, 30, 320, 60},
    [R_TITLE] = {8, 6, 310, 19},
    [R_ICON] = {14, 102, 32, 32},
    [R_HEADING] = {58, 101, 254, 15},
    [R_MESSAGE] = {58, 118, 254, 45},   /* a line of Tahoma takes 15 */
    [R_PROGRAM_LABEL] = {14, 167, 86, 15},
    [R_PROGRAM] = {104, 167, 208, 15},
    [R_ACTION_LABEL] = {14, 183, 86, 15},
    [R_ACTION] = {104, 183, 208, 30},
    [R_USER_LABEL] = {14, 218, 86, 15},
    [R_USER] = {104, 214, 202, 21},
    [R_DROP] = {288, 215, 17, 19},
    [R_PASSWORD_LABEL] = {14, 246, 86, 15},
    [R_PASSWORD] = {104, 242, 202, 21},
    [R_ERROR] = {14, 267, 298, 15},
    [R_OK] = {154, 288, 75, 23},
    [R_CANCEL] = {237, 288, 75, 23},
};
#define HEIGHT 325
#define CAPTION 30
#define SIDE 3

typedef struct {
    Dialog base;
    int dpi;
    Rect rects[R_COUNT];
    int width, height, side, caption;
    Luna *luna;
    Bitmap *banner;
} XpDialog;

static void size(Dialog *dialog, const Prompt *prompt, int *width, int *height)
{
    XpDialog *x = (XpDialog *)dialog;
    (void)prompt;
    *width = x->width;
    *height = x->height;
}

static Target target(Dialog *dialog, const Prompt *prompt, int px, int py)
{
    XpDialog *x = (XpDialog *)dialog;
    static const struct {
        int rect;
        Target target;
    } places[] = {{R_OK, T_OK}, {R_CANCEL, T_CANCEL}, {R_USER, T_USER}};
    (void)prompt;
    for (gsize i = 0; i < G_N_ELEMENTS(places); i++) {
        Rect r = x->rects[places[i].rect];
        if (r.x <= px && px < r.x + r.w && r.y <= py && py < r.y + r.h)
            return places[i].target;
    }
    return T_NONE;
}

/* STRING in the rectangle: Tahoma, or Japanese XP's MS UI Gothic 9 points. */
static void text(XpDialog *x, cairo_t *cr, const char *string, Rect rect, TextBox box)
{
    if (!box.family)
        box.family = "Tahoma";
    if (!box.points)
        box.points = 8;
    if (!strcmp(session_language(), "ja")) {
        box.family = "MS UI Gothic";
        box.points = 9;
    }
    box.dpi = x->dpi;
    box.loose = TRUE;
    text_box(cr, string, rect, &box);
}

static void field(XpDialog *x, cairo_t *cr, Rect rect, const char *section, const char *fill_section)
{
    double fill[3], border[3];
    luna_color(x->luna, fill_section, "FillColor", fill);
    luna_color(x->luna, section, "BorderColor", border);
    cairo_set_source_rgb(cr, fill[0], fill[1], fill[2]);
    cairo_rectangle(cr, rect.x, rect.y, rect.w, rect.h);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, border[0], border[1], border[2]);
    cairo_set_line_width(cr, 1);
    cairo_rectangle(cr, rect.x + .5, rect.y + .5, rect.w - 1, rect.h - 1);
    cairo_stroke(cr);
}

/* Ours: a night-blue shield with a silver rim and LunaticOS's crescent moon, in
 * the square at X, Y of side S. */
static void shield_outline(cairo_t *cr, double x, double y, double s, double inset)
{
    double u = x + inset, v = y + inset, k = s - 2 * inset;
    cairo_new_path(cr);
    cairo_move_to(cr, u + k * .5, v);
    cairo_curve_to(cr, u + k * .66, v + k * .1, u + k * .84, v + k * .14, u + k * .95, v + k * .14);
    cairo_curve_to(cr, u + k * .97, v + k * .6, u + k * .8, v + k * .86, u + k * .5, v + k);
    cairo_curve_to(cr, u + k * .2, v + k * .86, u + k * .03, v + k * .6, u + k * .05, v + k * .14);
    cairo_curve_to(cr, u + k * .16, v + k * .14, u + k * .34, v + k * .1, u + k * .5, v);
    cairo_close_path(cr);
}

static void shield(cairo_t *cr, double x, double y, double s)
{
    cairo_save(cr);
    cairo_pattern_t *rim = cairo_pattern_create_linear(x, y, x + s, y + s);
    cairo_pattern_add_color_stop_rgb(rim, 0, .97, .98, 1);
    cairo_pattern_add_color_stop_rgb(rim, 1, .52, .57, .68);
    shield_outline(cr, x, y, s, 0);
    cairo_set_source(cr, rim);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(rim);
    cairo_set_source_rgb(cr, .25, .3, .42);
    cairo_set_line_width(cr, 1);
    cairo_stroke(cr);
    cairo_pattern_t *night = cairo_pattern_create_linear(x, y, x + s * .6, y + s);
    cairo_pattern_add_color_stop_rgb(night, 0, .36, .42, .78);
    cairo_pattern_add_color_stop_rgb(night, 1, .07, .07, .28);
    shield_outline(cr, x, y, s, s * .1);
    cairo_set_source(cr, night);
    cairo_fill(cr);
    cairo_pattern_destroy(night);
    cairo_push_group(cr);
    cairo_pattern_t *glow = cairo_pattern_create_linear(x, y + s * .25, x, y + s * .75);
    cairo_pattern_add_color_stop_rgb(glow, 0, 1, .98, .8);
    cairo_pattern_add_color_stop_rgb(glow, 1, .96, .84, .45);
    cairo_set_source(cr, glow);
    cairo_new_path(cr);
    cairo_arc(cr, x + s * .47, y + s * .48, s * .25, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_pattern_destroy(glow);
    cairo_set_operator(cr, CAIRO_OPERATOR_DEST_OUT);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_new_path(cr);
    cairo_arc(cr, x + s * .59, y + s * .42, s * .21, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_pop_group_to_source(cr);
    cairo_paint(cr);
    cairo_restore(cr);
}

static void draw(Dialog *dialog, cairo_t *cr, const Prompt *prompt)
{
    XpDialog *x = (XpDialog *)dialog;
    Luna *luna = x->luna;
    const Rect *r = x->rects;
    int width = x->width, height = x->height, side = x->side, caption = x->caption, dpi = x->dpi;
    double color[3];
    const Request *request = prompt->request;
    gboolean busy = prompt->checking != NULL;

    luna_color(luna, "globals", "EdgeFillColor", color);
    cairo_set_source_rgb(cr, color[0], color[1], color[2]);
    cairo_rectangle(cr, side, caption, width - 2 * side, height - caption - side);
    cairo_fill(cr);
    luna_part(luna, cr, "Window.Caption", 0, (Rect){0, 0, width, caption}, dpi);
    luna_part(luna, cr, "Window.FrameLeft", 0, (Rect){0, caption, side, height - caption - side}, dpi);
    luna_part(luna, cr, "Window.FrameRight", 0, (Rect){width - side, caption, side, height - caption - side}, dpi);
    luna_part(luna, cr, "Window.FrameBottom", 0, (Rect){0, height - side, width, side}, dpi);
    TextBox title = {.family = "Trebuchet MS", .points = 10, .bold = TRUE, .color = {1, 1, 1}, .shadow = TRUE};
    luna_color(luna, "Window", "TextShadowColor", title.shadow_color);
    text(x, cr, word(TITLE), r[R_TITLE], title);
    stretch(cr, x->banner->surface, (Rect){0, 0, x->banner->width, x->banner->height}, r[R_BANNER], dpi != 96);

    shield(cr, r[R_ICON].x, r[R_ICON].y, r[R_ICON].w);
    text(x, cr, word(HEADING), r[R_HEADING], (TextBox){.bold = TRUE});
    text(x, cr, request->message, r[R_MESSAGE], (TextBox){.lines = 3});
    text(x, cr, word("Program:"), r[R_PROGRAM_LABEL], (TextBox){0});
    text(x, cr, word(request->program), r[R_PROGRAM], (TextBox){0});
    text(x, cr, word("Action:"), r[R_ACTION_LABEL], (TextBox){0});
    text(x, cr, request->action, r[R_ACTION], (TextBox){.lines = 2});

    text(x, cr, word("User name:"), r[R_USER_LABEL], (TextBox){0});
    field(x, cr, r[R_USER], "Combobox", "Combobox");
    char *name = plain(prompt_name(prompt), MAX_NAME);
    Rect user = r[R_USER];
    text(x, cr, name, (Rect){user.x + dpi_px(5, dpi), user.y + dpi_px(3, dpi), user.w - dpi_px(26, dpi), dpi_px(15, dpi)},
         (TextBox){0});
    g_free(name);
    int state = busy ? 3 : prompt->pressed == T_USER && prompt->hover == T_USER ? 2 : prompt->hover == T_USER ? 1 : 0;
    luna_part(luna, cr, "Combobox.DropDownButton", state, r[R_DROP], dpi);
    luna_glyph(luna, cr, "Combobox.DropDownButton", state, r[R_DROP], dpi);

    text(x, cr, word("Password:"), r[R_PASSWORD_LABEL], (TextBox){0});
    field(x, cr, r[R_PASSWORD], "edit", busy ? "edit.edittext(Disabled)" : "edit");
    password_dots(cr, prompt, r[R_PASSWORD], dpi);
    if (prompt->error && *prompt->error)
        text(x, cr, prompt->error, r[R_ERROR], (TextBox){.color = {.65, 0, 0}});

    static const struct {
        int rect;
        Target target;
        const char *label;
    } buttons[] = {{R_OK, T_OK, "OK"}, {R_CANCEL, T_CANCEL, "Cancel"}};
    for (int i = 0; i < 2; i++) {
        /* button.bmp: normal, hot, pressed, disabled, the default button. */
        gboolean ok = buttons[i].target == T_OK;
        if (ok && busy)
            state = 3;
        else if (prompt->hover == buttons[i].target)
            state = prompt->pressed == buttons[i].target ? 2 : 1;
        else
            state = ok ? 4 : 0;
        luna_part(luna, cr, "button.pushbutton", state, r[buttons[i].rect], dpi);
        TextBox label = {.center = TRUE};
        if (state == 3)
            luna_color(luna, "button.pushbutton(disabled)", "TextColor", label.color);
        text(x, cr, ok ? buttons[i].label : word(buttons[i].label), r[buttons[i].rect], label);
    }
}

/* XP's fade behind "Turn off computer". */
static void fade(Dialog *dialog, guint8 *data, int width, int height)
{
    (void)dialog;
    for (gsize i = 0; i < (gsize)width * height; i++) {
        guint8 *p = data + 4 * i, rgb[3] = {p[2], p[1], p[0]};
        dim_color(rgb, rgb);
        p[2] = rgb[0], p[1] = rgb[1], p[0] = rgb[2];
    }
}

/* Where the part NAME is, for the tests (permission.c's "place"). */
static gboolean place(Dialog *dialog, const Prompt *prompt, const char *name, Rect *rect)
{
    static const struct {
        const char *name;
        int rect;
    } places[] = {{"message", R_MESSAGE}, {"program", R_PROGRAM}, {"action", R_ACTION}, {"user", R_USER},
                  {"password", R_PASSWORD}, {"error", R_ERROR}, {"ok", R_OK}, {"cancel", R_CANCEL}};
    (void)prompt;
    for (gsize i = 0; i < G_N_ELEMENTS(places); i++)
        if (!strcmp(name, places[i].name)) {
            *rect = ((XpDialog *)dialog)->rects[places[i].rect];
            return TRUE;
        }
    return FALSE;
}

static const char *problem_of(Dialog *dialog)
{
    return luna_missing(((XpDialog *)dialog)->luna);
}

Dialog *xp_dialog(const char *assets, int dpi, char **problem)
{
    XpDialog *x = g_new0(XpDialog, 1);
    char *theme = g_build_filename(assets, THEME, NULL), *credui = g_build_filename(assets, CREDUI, NULL);
    Resources *resources;
    gsize size_of;
    const guint8 *data;

    x->base = (Dialog){size, target, draw, fade, {58 / 255.0, 110 / 255.0, 165 / 255.0}, problem_of, place};
    x->dpi = dpi;
    for (int i = 0; i < R_COUNT; i++)
        x->rects[i] = (Rect){dpi_px(RECTS[i].x, dpi), dpi_px(RECTS[i].y, dpi), dpi_px(RECTS[i].w, dpi),
                             dpi_px(RECTS[i].h, dpi)};
    x->side = dpi_px(SIDE, dpi);
    x->caption = dpi_px(CAPTION, dpi);
    x->width = x->rects[R_BANNER].w + 2 * x->side;
    x->height = dpi_px(HEIGHT, dpi);
    x->luna = luna_open(theme, problem);
    g_free(theme);
    if (!x->luna)
        return NULL;
    resources = res_open(credui);
    data = resources ? res_find(resources, RT_BITMAP, BANNER, &size_of) : NULL;
    x->banner = data ? bitmap_decode(data, size_of, KEY_NONE, FALSE, FALSE) : NULL;
    if (!x->banner) {
        *problem = g_strdup_printf("%s: no bitmap %d", credui, BANNER);
        g_free(credui);
        return NULL;
    }
    g_free(credui);
    return &x->base;
}
