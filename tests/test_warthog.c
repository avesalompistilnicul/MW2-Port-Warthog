/* The port's Thrustmaster HOTAS Warthog support, without the game's files: INPUT.MAP's numbered stick inputs (ButtonN,
 * AxisN, HatN<dir>) on the wstick / wthrottle devices, the Warthog's USB ids, its axis shaping, and the Cockpit Controls'
 * built-in Warthog defaults written as INPUT.MAP and read back. */
#include <math.h>
#include <stdlib.h>
#include "inputmap.h"
#include "cockpitcfg.h"
#define CHK(x) do { if (!(x)) { printf("FAIL %s\n", #x); fails++; } } while (0)
static int fails;
static void parse_str(inputmap *m, const char *in)
{
    FILE *f = fmemopen((void *)in, strlen(in), "r");
    memset(m, 0, sizeof *m);
    im_parse_input(m, f);
    fclose(f);
}
static const im_cond *find(const inputmap *m, const char *control)
{
    int i;
    for (i = 0; i < m->nrules; i++) if (strcmp(m->rules[i].name, control) == 0 && m->rules[i].ncond) return &m->rules[i].c[0];
    return NULL;
}
int main(void)
{
    inputmap m;
    const im_cond *c;
    parse_str(&m, "weapon_fire {\n+ wstick Button1\n}\nweapon_cycle {\n+ wthrottle Button32\n}\nthrottle {\n- wthrottle Axis3\n}\n"
                  "torso_pan {\n+ wstick Axis1\n}\njumpjet_fire_left {\n+ wstick HatLeft\n}\nglance_up {\n+ wthrottle Hat2Up\n}\n"
                  "advance_target {\n+ joystick Button7\n}\ntarget_reticle {\n+ wstick Button100\n}\n");
    CHK((c = find(&m, "weapon_fire")) && c->device == 1 && c->unit == IM_UNIT_WSTICK && c->code == 0);
    CHK((c = find(&m, "weapon_cycle")) && c->device == 1 && c->unit == IM_UNIT_WTHROTTLE && c->code == 31);
    CHK((c = find(&m, "throttle")) && c->sign == -1 && c->unit == IM_UNIT_WTHROTTLE && c->code == 102);
    CHK((c = find(&m, "torso_pan")) && c->unit == IM_UNIT_WSTICK && c->code == 100);
    CHK((c = find(&m, "jumpjet_fire_left")) && c->code == 203);
    CHK((c = find(&m, "glance_up")) && c->code == 204);
    CHK((c = find(&m, "advance_target")) && c->unit == IM_UNIT_STICK && c->code == 6);   /* numbered buttons on the GIDDI stick too */
    CHK((c = find(&m, "target_reticle")) && c->code == -100);                          /* out of range: never held */
    CHK(im_uses_unit(&m, IM_UNIT_WSTICK) && im_uses_unit(&m, IM_UNIT_WTHROTTLE) && im_uses_unit(&m, IM_UNIT_STICK));
    CHK(im_generic_input("Axis0") == -100 && im_generic_input("Button1x") == -100 && im_generic_input("Hat5Up") == -100);
    /* nothing connected: no button held, no axis */
    CHK(!im_held(&m, "weapon_fire", (const bool[SDL_SCANCODE_COUNT]){0}));
    CHK(im_read_axis(find(&m, "throttle"), 0) == 0.0f);
    /* the USB ids */
    CHK(im_warthog_kind(0x044f, 0x0402, "x") == IM_UNIT_WSTICK && im_warthog_kind(0x044f, 0x0404, "x") == IM_UNIT_WTHROTTLE);
    CHK(im_warthog_kind(0, 0, "Thrustmaster Throttle - HOTAS Warthog") == IM_UNIT_WTHROTTLE);
    CHK(im_warthog_kind(0, 0, "Joystick - HOTAS Warthog") == IM_UNIT_WSTICK && im_warthog_kind(0x045e, 0x028e, "Xbox") == 0);
    /* shaping: the stick's 3 % dead zone, the throttle linear */
    CHK(im_warthog_axis(IM_UNIT_WSTICK, 0.02f) == 0.0f && im_warthog_axis(IM_UNIT_WSTICK, -1.0f) == -1.0f);
    CHK(fabsf(im_warthog_axis(IM_UNIT_WSTICK, 0.515f) - 0.5f) < 1e-5f);
    CHK(im_warthog_axis(IM_UNIT_WTHROTTLE, 0.01f) == 0.01f && im_warthog_axis(IM_UNIT_WTHROTTLE, 0.0f) == 0.0f);
    {   /* Cockpit Controls with the keyboard (no GIDDI files here) and both Warthog halves selected */
        static cc_device dev[CC_DEVICES];
        static char out[65536];
        cc_config cfg;
        int sel[CC_DEVICES] = {0};
        size_t n;
        cc_devices(dev, "/nonexistent");
        CHK(dev[CC_WSTICK].present && dev[CC_WTHROTTLE].present && !dev[0].present);
        CHK(dev[CC_WSTICK].nbutton == 23 && dev[CC_WTHROTTLE].nbutton == 36 && dev[CC_WTHROTTLE].naxis == 5);
        CHK(strcmp(CC_DEVNAME[CC_WSTICK], "wstick") == 0 && strcmp(CC_DEVNAME[CC_WTHROTTLE], "wthrottle") == 0);
        sel[2] = sel[CC_WSTICK] = sel[CC_WTHROTTLE] = 1;
        CHK(cc_merge_defaults(&cfg, "/nonexistent", sel) == 0);
        CHK(cfg.b[0][2].device == CC_WSTICK && cfg.b[0][3].device == CC_WSTICK);          /* stick X / Y: the torso */
        CHK(cfg.b[0][1].device == CC_WTHROTTLE && cfg.b[0][0].device == CC_WTHROTTLE);    /* slew: legs, right lever: throttle */
        CHK(cfg.b[0][7].device == CC_WSTICK && cfg.b[1][7].device == CC_WTHROTTLE);       /* both recentre: levels 0 and 1 */
        {
            char t[96];
            cc_describe(&cfg.b[0][17], dev, t, sizeof t);
            CHK(strcmp(t, "Stick TG1 Trigger") == 0);
        }
        n = cc_generate(&cfg, dev, sel, out, sizeof out);
        CHK(n > 0);
        CHK(strstr(out, "torso_pan {\r\n\t+ wstick\tAxis1\r\n}") != NULL);
        CHK(strstr(out, "torso_tilt {\r\n\t- wstick\tAxis2\r\n}") != NULL);
        CHK(strstr(out, "throttle {\r\n\t- wthrottle\tAxis3\r\n}") != NULL);
        CHK(strstr(out, "legs_pan_delta {\r\n\t+ wthrottle\tAxis1\r\n}") != NULL);
        CHK(strstr(out, "weapon_fire {\r\n\t+ wstick\tButton1\r\n}") != NULL);
        CHK(strstr(out, "jumpjet_fire_forward {\r\n\t+ wstick\tHatUp\r\n}") != NULL);
        CHK(strstr(out, "zoom_factor_minus {\r\n\t+ wthrottle\tButton9\r\n}") != NULL);
        /* and the sim reads it back */
        {
            FILE *f = fmemopen(out, n, "r");
            memset(&m, 0, sizeof m);
            im_parse_input(&m, f);
            fclose(f);
            CHK(m.nrules > 30);
            CHK((c = find(&m, "torso_tilt")) && c->sign == -1 && c->unit == IM_UNIT_WSTICK && c->code == 101);
            CHK((c = find(&m, "weapon_fire_group_2")) && c->unit == IM_UNIT_WSTICK && c->code == 5);
            CHK((c = find(&m, "glance_left")) && c->code == 17);
        }
        if (getenv("WARTHOG_MAP_OUT")) { FILE *f = fopen(getenv("WARTHOG_MAP_OUT"), "wb"); if (f) { fwrite(out, 1, n, f); fclose(f); } }
    }
    printf("warthog: %s\n", fails ? "FAILED" : "ok");
    return fails != 0;
}
