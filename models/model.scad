// BELEMA V35 — FULL ASSEMBLY (standalone)
// Only change this turn: six column pockets on top_cover_printable() are cut
// from the REAR/underside face (Z = cover_t) instead of the front face (Z = 0).
// Middle locating pillar + cuvette-holder clearance hole kept.
$fn=48;

// ---------------- GLOBAL DIMENSIONS ----------------
W=210; D=195; Hb=65; cover_t=8; wall=2.4; floor_t=3; corner=7; clr=0.30;
rim_in=4.6; ledge_h=4;
groove_a=1.2; groove_w=1.2+2*clr; groove_d=3.1;
lip_a=groove_a+clr; lip_w=1.2; lip_h=2.8;

bay_in=[118,78,34]; pack=[108,68,28];
bay_wall=2.4; bay_ceil=3; bay_cover_t=3; reb_clr=0.50;
bay_x0=(W-bay_in[0])/2; bay_y0=8.8;
bay_ox=bay_x0-bay_wall; bay_oy=bay_y0-bay_wall;
bay_ow=bay_in[0]+2*bay_wall; bay_od=bay_in[1]+2*bay_wall;
bay_top=floor_t+bay_in[2]+bay_ceil;
pack_x0=(W-pack[0])/2; pack_y0=bay_y0+(bay_in[1]-pack[1])/2;

bboss_d=5.6; bboss_off=2.7; bpilot_d=2.5; bpilot_depth=12;
bcs_d=6.2; bcs_h=1.8; bscrew_d=3.4;
lip_seg_len=102; lip_seg_wid=62;
slot_w=10; slot_h=2.5;
cab_slot=[12,3.5]; cab_slot_x=bay_x0+30; cab_slot_y=bay_y0+bay_in[1]-3.8;

col_od=9; cbore_d=6.2; cb_top=5.4; col_bore=3.4; insert_d=4.2; cover_pocket=6.5;
cols=[ [8.4,8.4], [W-8.4,8.4], [8.4,95], [W-8.4,95], [8.4,D-8.4], [W-8.4,D-8.4] ];

cuv=[12.5,12.5,45]; cuv_open=14.0; grip_h=10;
hold_x=142.5; hold_y=90; hold_w=55; hold_d=45;
base_t=Hb+cover_t+grip_h-cuv[2]-floor_t;
hold_cx=hold_x+hold_w/2; hold_cy=hold_y+hold_d/2;
pocket_floor=floor_t+base_t;
tower_w=18.2; tower_d=30; ap_wall=2.5; hold_top=Hb-0.4;
axis_z=pocket_floor+1.25+3;

led_ap_inner=5.0; led_ap_outer=8.4; led_ap_step_depth=ap_wall;
sen_ap_inner=5.0; sen_ap_outer=8.5; sen_ap_step_depth=ap_wall;
sen_ap=[5,4];

brk_t=3; led_pl=[30,16]; sen_pl=[28,20.4]; slot_len=3;
sen_holes=[20.32,12.7]; led_d=5.2;
collar=17.2; collar_h=2.5; recess=17.8;

// ---------------- CUVETTE-HOLDER BODY SUPPORTS (3 bosses: front, middle, rear) ----------------
ear_x=hold_x+hold_w;                         // 197.5
ear_y=[hold_y+6, hold_y+hold_d-6];           // [96, 129]
ear_z=9;
cuv_screw_x=ear_x+4;                         // 201.5
cuv_screw_y=ear_y;
cuv_mid_x=cuv_screw_x;                       // 201.5
cuv_mid_y=hold_cy;                           // 112.5

// Middle locating pillar for cuvette-holder alignment (kept)
mid_pillar_x = hold_cx;                      // 170.0
mid_pillar_y = hold_cy;                      // 112.5
mid_pillar_d = 6.0;
mid_pillar_h = ear_z - floor_t;              // 6.0 mm

heater=[72,40]; ch_x1=87; ch_y0=100; ch_y1=148.8;
ch_h=25;
hm_plate=[74,42]; hm_x=7; hm_y=103.5; hm_t=3; hm_boss_h=5;
hm_stand_h=3; hm_stand_d=6; hm_pat=[58,28];
ntc_d=6.2; cutoff=[14,22,6];

scr_pcb=[101.5,101.5]; scr_display_margin=5.5;
scr_active=[scr_pcb[0]-2*scr_display_margin, scr_pcb[1]-2*scr_display_margin];
scr_margin=0.5; scr_rear_pocket=[scr_pcb[0]+2*scr_margin, scr_pcb[1]+2*scr_margin];
scr_lip_thickness=2.0; scr_cx=W/2; scr_cy=57; scr_thick=12.1;
scr_hole_pat=[60.8,60.8]; scr_post_d=6; scr_pilot=2.5;
scr_wedge_len=26; scr_wedge_in=2.5; scr_sleeve_wall=2.4;
scr_seat_z=Hb+cover_t-scr_thick;
tray=[98,64]; tray_t=3; tray_x=(W-tray[0])/2; tray_y=scr_cy-tray[1]/2;
tray_hole_dx=91; tray_hole_dy=56; tray_boss_d=7; tray_boss_h=4;
tray_z=bay_top+tray_boss_h; scr_top=Hb+cover_t;
post_z0=tray_z+tray_t; post_h=scr_top-scr_thick-post_z0;
relief=[35,10,3.5]; relief_x=scr_cx-17.5; relief_y=scr_cy+scr_pcb[1]/2-6;
usb=[12.4,6.6]; usb_x=scr_cx; usb_z=bay_top+13;
jack_d=12.5; jack_x=W-40; jack_z=25;
sw=[20,13]; sw_z=25; sw_x=jack_x-(jack_d/2+8+sw[0]/2);
vent_n=7; vent_w=1.6; vent_h=12; vent_pitch=5;

dock_integral=0;
dock_c=[46.5,140]; dock_od=86; dock_spigot=74.0; dock_open=74.6;
dock_t=5; dock_flange_t=3;
ear_r=37.5; ear_ang=[45,135,225,315]; ear_od=9;
ear_boss_d=8; ear_boss_h=4; ear_pilot_d=2.5; ear_hole=3.4; ear_cb=6.2;
tube_n=10; tube_d=17; tube_pcd=64.72; tube_ang0=0;
sleeve_d=19.4; sleeve_h=0;

therm_hole=8; therm_cap_d=11.8; therm_cap_h=2.5;
therm_guide_od=12.0; therm_guide_h=2.5; therm_guide_wall=2.0;
therm_x=10; therm_y=186; therm_cap_lead=0.5;

htc_w=72.8; htc_d=41;
htc_depth_total=30; htc_under_depth=htc_depth_total-cover_t;
htc_wall=2.4; htc_vent_n=4; htc_vent_w=1.5; htc_vent_h=16; htc_vent_pitch=14;
htc_boss_d=6.0; htc_boss_pilot_d=2.5; htc_boss_inset=6;
htc_cx=144; htc_cy=165; htc_c=[htc_cx, htc_cy];

heater_top=floor_t+hm_boss_h+hm_t+hm_stand_h;
plate_d=76; plate_z0=Hb-20; hplate_t=12;
well_d=17.4; cuv_well=13.4;
plate_boss_d=dock_open-2*0.3;
plate_boss_top=Hb+cover_t-dock_t-0.3;
well_depth=14; probe_d=8.4; tab_w=16;

pt_wall=2.4; pt_gap=4.6; pt_y0=90.6;
pt_y1=pt_y0+2*pt_wall+pt_gap; pt_x0=90; pt_x1=pt_x0+2*pt_wall+pt_gap;

SCR_CX=105.0; SCR_CY=50.0;
HTC_X=47.4; HTC_Y=160.0;
DOCK_X=163.5; DOCK_Y=140.0;
CUV_X=40.0; CUV_Y=112.5;
scr_rear=86.6; scr_front=73.5; scr_rear_depth=5.5; scr_front_depth=2.5;

FOOT_D=14; FOOT_H=3; FOOT_INSET=14;

// ---------------- HELPERS ----------------
module rbox(sz=[10,10,10], r=4) {
    hull() for(x=[r,sz[0]-r], y=[r,sz[1]-r])
        translate([x,y,0]) cylinder(h=sz[2], r=r);
}
module rbox_in(i,z,h) { translate([i,i,z]) rbox([W-2*i, D-2*i, h], corner-i); }
module ring_g(a,b,z,h) { difference(){ rbox_in(a,z,h); rbox_in(b,z-.1,h+.2); } }
module bx(x,y,z,w,d,h) { translate([x,y,z]) cube([w,d,h]); }
module vents_y(x0,y0,z0) { for (i=[0:vent_n-1]) bx(x0,y0+i*vent_pitch,z0,wall+.3,vent_w,vent_h); }

module bay_bosses() {
    for (x=[bay_x0+bboss_off, bay_x0+bay_in[0]-bboss_off],
         y=[bay_y0+bboss_off, bay_y0+bay_in[1]-bboss_off])
        translate([x,y,floor_t]) difference() {
            cylinder(h=bay_in[2], d=bboss_d);
            translate([0,0,-.1]) cylinder(h=bpilot_depth+.1, d=bpilot_d);
            translate([0,0,bay_in[2]-6]) cylinder(h=6.1, d=bpilot_d);
        }
}

// ---------------- CUVETTE-HOLDER BODY SUPPORTS (3x) ----------------
module cuvette_body_supports() {
    translate([cuv_screw_x, cuv_screw_y[0], floor_t]) difference() {
        cylinder(h = ear_z - floor_t + 0.1, d = 8);
        translate([0, 0, -.1]) cylinder(h = ear_z - floor_t + 0.3, d = bpilot_d);
    }
    translate([cuv_mid_x, cuv_mid_y, floor_t]) difference() {
        cylinder(h = ear_z - floor_t + 0.1, d = 8);
        translate([0, 0, -.1]) cylinder(h = ear_z - floor_t + 0.3, d = bpilot_d);
    }
    translate([cuv_screw_x, cuv_screw_y[1], floor_t]) difference() {
        cylinder(h = ear_z - floor_t + 0.1, d = 8);
        translate([0, 0, -.1]) cylinder(h = ear_z - floor_t + 0.3, d = bpilot_d);
    }
}
module middle_pillar() {
    translate([mid_pillar_x, mid_pillar_y, floor_t])
        cylinder(h = mid_pillar_h + 0.1, d = mid_pillar_d);
}

// ---------------- BODY ----------------
module partition() {
    h=Hb-floor_t;
    bx(wall-.1, pt_y0, floor_t, pt_x1-wall+.1, pt_wall, h);
    bx(wall-.1, pt_y1-pt_wall, floor_t, pt_x1-wall+.1, pt_wall, h);
    bx(pt_x1-pt_wall, pt_y0, floor_t, pt_wall, D-wall-pt_y0+.1, h);
    bx(pt_x0, pt_y1-pt_wall, floor_t, pt_wall, D-wall-(pt_y1-pt_wall)+.1, h);
    for (x=[34,62,86]) bx(x, pt_y0, floor_t, 2, pt_y1-pt_y0, h);
    for (y=[130,160,185]) bx(pt_x0, y, floor_t, pt_x1-pt_x0, 2, h);
}
module partition_cuts() {
    bx(15, pt_y0-.2, 9.8, 10, (ch_y0+wall+.2)-(pt_y0-.2), 6.4);
    bx(pt_x0-.1, 145, 20, pt_x1-pt_x0+.2, 10, 6);
    bx(pt_x0-.1, 167, 20, pt_x1-pt_x0+.2, 10, 6);
}
module body_core() {
    difference() {
        union() {
            difference() {
                rbox([W,D,Hb], corner);
                translate([wall,wall,floor_t]) rbox([W-2*wall,D-2*wall,Hb], corner-wall);
            }
            ring_g(wall-.1, rim_in, Hb-ledge_h, ledge_h);
            bx(bay_ox, bay_oy, floor_t, bay_ow, bay_od, bay_top-floor_t);
            for (c=cols) translate([c[0],c[1],floor_t]) cylinder(h=Hb-floor_t, d=col_od);
            bx(wall-.1, ch_y0-.2, floor_t, ch_x1-wall+.1, wall+.2, ch_h);
            bx(ch_x1-wall, ch_y0, floor_t, wall, ch_y1-ch_y0, ch_h);
            bx(wall-.1, ch_y1-wall, floor_t, ch_x1-wall+.1, wall, ch_h);
            for (x=[hm_x+2.5, hm_x+hm_plate[0]-2.5], y=[hm_y+2.5, hm_y+hm_plate[1]-2.5])
                translate([x,y,floor_t-.1]) difference() {
                    cylinder(h=hm_boss_h+.1, d=7);
                    translate([0,0,hm_boss_h-7]) cylinder(h=7.1, d=bpilot_d);
                }
            partition();
            cuvette_body_supports();
            middle_pillar();
        }
        ring_g(groove_a, groove_a+groove_w, Hb-groove_d, groove_d+.2);
        bx(bay_x0, bay_y0, floor_t-.1, bay_in[0], bay_in[1], bay_in[2]+.1);
        bx(bay_x0-1.2, bay_y0-1.2, bay_top-bay_ceil, bay_in[0]+2.4, bay_in[1]+2.4, bay_ceil+.2);
        bx(bay_x0-reb_clr, bay_y0-reb_clr, -.1, bay_in[0]+2*reb_clr, bay_in[1]+2*reb_clr, floor_t+.1);
        for (x=[bay_x0+bboss_off, bay_x0+bay_in[0]-bboss_off],
             y=[bay_y0+bboss_off, bay_y0+bay_in[1]-bboss_off])
            translate([x,y,-.1]) cylinder(h=floor_t+.1, d=9+2*reb_clr);
        for (c=cols) {
            translate([c[0],c[1],-.1]) cylinder(h=cb_top+.1, d=cbore_d);
            translate([c[0],c[1],cb_top-.1]) cylinder(h=Hb-cb_top+.3, d=col_bore);
        }
        bx(usb_x-usb[0]/2, -.1, usb_z-usb[1]/2, usb[0], wall+.3, usb[1]);
        bx(sw_x-sw[0]/2, D-wall-.1, sw_z-sw[1]/2, sw[0], wall+.3, sw[1]);
        translate([jack_x, D-wall-.1, jack_z]) rotate([-90,0,0]) cylinder(h=wall+.3, d=jack_d);
        vents_y(-.1, 22, Hb-22); vents_y(W-wall-.2, 22, Hb-22);
        vents_y(-.1, 108, 22);
        partition_cuts();
    }
}
module body_seating_feet() {
    for (x=[FOOT_INSET, W-FOOT_INSET], y=[FOOT_INSET, D-FOOT_INSET])
        translate([x,y,-FOOT_H+0.4]) cylinder(h=FOOT_H, d=FOOT_D, $fn=64);
}
module body() {
    union() { body_core(); bay_bosses(); body_seating_feet(); }
}

// ---------------- COVER ----------------
module top_cover_printable() {
    difference() {
        union() {
            rbox([W,D,cover_t], corner);
            ring_g(lip_a, lip_a+lip_w, cover_t-0.1, lip_h+0.1);
            translate([CUV_X-collar/2, CUV_Y-collar/2, cover_t-0.1])
                cube([collar, collar, collar_h+0.1]);
            for (a=ear_ang)
                translate([DOCK_X+ear_r*cos(a), DOCK_Y+ear_r*sin(a), cover_t-0.1])
                    cylinder(h=ear_boss_h+0.1, d=ear_boss_d);
        }
        translate([SCR_CX-scr_rear/2, SCR_CY-scr_rear/2, cover_t-scr_rear_depth])
            cube([scr_rear, scr_rear, scr_rear_depth+0.1]);
        translate([SCR_CX-scr_front/2, SCR_CY-scr_front/2, -0.1])
            cube([scr_front, scr_front, scr_front_depth+0.1]);
        translate([DOCK_X, DOCK_Y, -0.1]) cylinder(h=cover_t+0.2, d=dock_open);
        translate([DOCK_X, DOCK_Y, -0.1]) cylinder(h=dock_flange_t+0.1, d=dock_od+2*clr);
        for (a=ear_ang) {
            translate([DOCK_X+ear_r*cos(a), DOCK_Y+ear_r*sin(a), -0.1])
                cylinder(h=dock_flange_t+0.1, d=ear_od+2*clr);
            translate([DOCK_X+ear_r*cos(a), DOCK_Y+ear_r*sin(a), cover_t - 0.1])
                cylinder(h=ear_boss_h + 0.2, d=ear_pilot_d);
            translate([DOCK_X+ear_r*cos(a), DOCK_Y+ear_r*sin(a), cover_t - 0.1])
                cylinder(h=1.2, d1=ear_pilot_d, d2=ear_hole);
        }
        translate([CUV_X-cuv_open/2, CUV_Y-cuv_open/2, -0.1])
            cube([cuv_open, cuv_open, cover_t+collar_h+0.2]);
        bx(HTC_X-htc_w/2, HTC_Y-htc_d/2, -0.1, htc_w, htc_d, cover_t+0.2);
        // ---- Six column pockets: cut from REAR/underside face (Z = cover_t) ----
        for (c=cols) translate([c[0], c[1], cover_t - 0.1])
            cylinder(h=cover_pocket+0.2, d=insert_d);
    }
}

// ---------------- CUVETTE HOLDER ----------------
module cuvette_holder() {
    union() {
        difference() {
            union() {
                bx(hold_x, hold_y, floor_t, hold_w, hold_d, base_t);
                bx(hold_cx-tower_w/2, hold_cy-tower_d/2, floor_t+base_t-.1,
                   tower_w, tower_d, hold_top-pocket_floor+.1);
                for (y=cuv_screw_y) bx(cuv_screw_x-4.1, y-4, ear_z, 8.2, 8, 3);
                bx(cuv_mid_x-4.1, cuv_mid_y-4, ear_z, 8.2, 8, 3);
            }
            translate([hold_cx-cuv_open/2, hold_cy-cuv_open/2, pocket_floor])
                cube([cuv_open, cuv_open, hold_top]);
            translate([hold_cx-recess/2, hold_cy-recess/2, hold_top-collar_h-.7])
                cube([recess, recess, collar_h+.8]);
            translate([hold_cx-cuv_open/2-1, hold_cy-cuv_open/2-1, hold_top-2])
                hull() {
                    translate([0,0,2]) cube([cuv_open+2, cuv_open+2, .1]);
                    translate([1,1,0]) cube([cuv_open, cuv_open, .1]);
                }
            translate([hold_cx - tower_w/2 - ap_wall, hold_cy, axis_z])
                rotate([0, 90, 0]) cylinder(h=led_ap_step_depth+0.1, d=led_ap_outer, $fn=64);
            translate([hold_cx - tower_w/2, hold_cy, axis_z])
                rotate([0, 90, 0]) cylinder(h=(cuv_open/2)+ap_wall+0.1, d=led_ap_inner, $fn=64);
            translate([hold_cx + cuv_open/2 + ap_wall, hold_cy, axis_z])
                rotate([0, -90, 0]) cylinder(h=sen_ap_step_depth+0.1, d=sen_ap_outer, $fn=64);
            translate([hold_cx + cuv_open/2, hold_cy, axis_z])
                rotate([0, -90, 0]) cylinder(h=(cuv_open/2)+ap_wall+0.1, d=sen_ap_inner, $fn=64);
            for (y=[hold_cy-11,hold_cy+11]) {
                translate([hold_cx-tower_w/2-.1, y, axis_z]) rotate([0,90,0]) cylinder(h=8.1, d=bpilot_d);
                translate([hold_cx+tower_w/2+.1, y, axis_z]) rotate([0,-90,0]) cylinder(h=8.1, d=bpilot_d);
            }
            for (y=cuv_screw_y)
                translate([cuv_screw_x, y, ear_z-.1]) {
                    cylinder(h=3.2, d=3.4);
                    translate([0,0,1.3]) cylinder(h=2, d=6.2);
                }
            translate([cuv_mid_x, cuv_mid_y, ear_z-.1]) {
                cylinder(h=3.2, d=3.4);
                translate([0,0,1.3]) cylinder(h=2, d=6.2);
            }
            translate([mid_pillar_x, mid_pillar_y, floor_t - 0.1])
                cylinder(h = base_t + 0.2, d = mid_pillar_d + 0.6);
            bx(hold_cx+tower_w/2-.1, hold_cy-(sen_pl[0]+4)/2,
               axis_z-sen_pl[1]/2-0.5, 13, sen_pl[0]+4,
               pocket_floor-(axis_z-sen_pl[1]/2-0.5)+.1);
            bx(hold_cx-tower_w/2-13+.1, hold_cy-(led_pl[0]+4)/2,
               axis_z-led_pl[1]/2-0.5, 13, led_pl[0]+4,
               pocket_floor-(axis_z-led_pl[1]/2-0.5)+.1);
        }
    }
}

// ---------------- OTHER PARTS ----------------
module bay_plate() {
    difference() {
        union() {
            bx(bay_x0-1.2+.5, bay_y0-1.2+.5, bay_top-bay_ceil, bay_in[0]+2.4-1.0, bay_in[1]+2.4-1.0, bay_ceil);
            for (x=[W/2-tray_hole_dx/2, W/2+tray_hole_dx/2],
                 y=[scr_cy-tray_hole_dy/2, scr_cy+tray_hole_dy/2])
                translate([x,y,bay_top-.1]) difference() {
                    cylinder(h=tray_boss_h+.1, d=tray_boss_d);
                    translate([0,0,tray_boss_h-3.8]) cylinder(h=3.9, d=bpilot_d);
                }
        }
        bx(cab_slot_x, cab_slot_y, bay_top-bay_ceil-.1, cab_slot[0], cab_slot[1], bay_ceil+.2);
        translate([W/2, scr_cy, bay_top-bay_ceil-.1]) cylinder(h=3.2, d=6.2);
    }
}
module battery_cover() {
    difference() {
        union() {
            translate([bay_x0, bay_y0, 0]) rbox([bay_in[0], bay_in[1], bay_cover_t], 3);
            for (x=[bay_x0+bboss_off, bay_x0+bay_in[0]-bboss_off],
                 y=[bay_y0+bboss_off, bay_y0+bay_in[1]-bboss_off])
                translate([x,y,0]) cylinder(h=bay_cover_t, d=9);
        }
        for (x=[bay_x0+bboss_off, bay_x0+bay_in[0]-bboss_off],
             y=[bay_y0+bboss_off, bay_y0+bay_in[1]-bboss_off])
            translate([x,y,-.1]) {
                cylinder(h=bay_cover_t+.2, d=bscrew_d);
                cylinder(h=bcs_h+.1, d1=bcs_d, d2=bscrew_d);
            }
        for (x=[W/2-27, W/2+27], y=[bay_y0+0.8, bay_y0+bay_in[1]-0.8-slot_h])
            bx(x-slot_w/2, y, -.1, slot_w, slot_h, bay_cover_t+.2);
    }
}
module heater_mount() {
    difference() {
        union() {
            bx(hm_x, hm_y, floor_t+hm_boss_h, hm_plate[0], hm_plate[1], hm_t);
            for (sx=[-1,1], sy=[-1,1])
                translate([hm_x+hm_plate[0]/2+sx*hm_pat[0]/2,
                           hm_y+hm_plate[1]/2+sy*hm_pat[1]/2,
                           floor_t+hm_boss_h+hm_t-.1])
                    difference() {
                        cylinder(h=hm_stand_h+.1, d=hm_stand_d);
                        translate([0,0,hm_stand_h-5]) cylinder(h=5.2, d=bpilot_d);
                    }
        }
        for (x=[hm_x+2.5, hm_x+hm_plate[0]-2.5],
             y=[hm_y+2.5, hm_y+hm_plate[1]-2.5])
            translate([x,y,floor_t+hm_boss_h-.1]) cylinder(h=hm_t+.2, d=3.4);
        translate([hm_x+hm_plate[0]/2, hm_y+hm_plate[1]/2, floor_t+hm_boss_h-.1])
            cylinder(h=hm_t+.2, d=ntc_d);
    }
}
module electronics_mount() {
    difference() {
        union() {
            bx(tray_x, tray_y, tray_z, tray[0], tray[1], tray_t);
            for (sx=[-1,1], sy=[-1,1])
                translate([scr_cx+sx*scr_hole_pat[0]/2, scr_cy+sy*scr_hole_pat[1]/2,
                           tray_z+tray_t-.1])
                    difference() {
                        cylinder(h=post_h+.1, d=scr_post_d);
                        translate([0,0,post_h-5]) cylinder(h=5.3, d=scr_pilot);
                    }
        }
        for (x=[W/2-tray_hole_dx/2, W/2+tray_hole_dx/2],
             y=[scr_cy-tray_hole_dy/2, scr_cy+tray_hole_dy/2])
            translate([x,y,tray_z-.1]) cylinder(h=tray_t+.2, d=3.4);
    }
}
module led_bracket() {
    difference() {
        union() {
            cube([led_pl[0], led_pl[1], brk_t]);
            translate([led_pl[0]/2, led_pl[1]/2, brk_t-.1]) cylinder(h=4.1, d=led_d+3.2);
        }
        translate([led_pl[0]/2, led_pl[1]/2, -.1]) cylinder(h=brk_t+4.3, d=led_d);
        translate([led_pl[0]/2, led_pl[1]/2, -.1]) cylinder(h=brk_t+.2, d=led_ap_inner);
    }
}
module sensor_bracket() {
    difference() {
        union() {
            cube([sen_pl[0], sen_pl[1], brk_t]);
            for (dy=[-1,1], dz=[-1,1])
                translate([sen_pl[0]/2+dy*sen_holes[0]/2,
                           sen_pl[1]/2+dz*sen_holes[1]/2, brk_t-.1])
                    cylinder(h=3.1, d=5);
        }
        translate([sen_pl[0]/2-sen_ap_inner/2, sen_pl[1]/2-sen_ap[1]/2, -.1])
            cube([sen_ap_inner, sen_ap[1], brk_t+.2]);
        for (dy=[-1,1], dz=[-1,1])
            translate([sen_pl[0]/2+dy*sen_holes[0]/2,
                       sen_pl[1]/2+dz*sen_holes[1]/2, brk_t-.1])
                cylinder(h=3.3, d=2.2);
    }
}
module insert_body() {
    cylinder(h=dock_t-dock_flange_t+.1, d=dock_spigot);
    translate([0,0,dock_t-dock_flange_t]) cylinder(h=dock_flange_t, d=dock_od);
    for (a=ear_ang) rotate([0,0,a]) translate([ear_r,0,dock_t-dock_flange_t])
        cylinder(h=dock_flange_t, d=ear_od);
}
module insert_screw_holes() {
    for (a=ear_ang) rotate([0,0,a]) translate([ear_r,0,-.1]) {
        cylinder(h=dock_t+.2, d=ear_hole);
        translate([0,0,dock_t-2]) cylinder(h=2.1, d=ear_cb);
    }
}
module ten_tube_insert() {
    difference() {
        union() {
            insert_body();
            for (i=[0:tube_n-1]) rotate([0,0,tube_ang0+i*360/tube_n])
                translate([tube_pcd/2, 0, -sleeve_h]) cylinder(h=sleeve_h+.1, d=sleeve_d);
        }
        for (i=[0:tube_n-1]) rotate([0,0,tube_ang0+i*360/tube_n])
            translate([tube_pcd/2, 0, 0]) {
                translate([0,0,-sleeve_h-.1]) cylinder(h=dock_t+sleeve_h+.2, d=tube_d);
                translate([0,0,dock_t-0.8]) cylinder(h=0.9, d1=tube_d, d2=tube_d+1.6);
            }
        insert_screw_holes();
    }
}
module cuvette_insert() {
    difference() {
        union() {
            insert_body();
            translate([-8.5, -8.5, -sleeve_h]) cube([17,17,sleeve_h+.1]);
        }
        translate([-cuv_open/2, -cuv_open/2, -sleeve_h-.1])
            cube([cuv_open, cuv_open, dock_t+sleeve_h+.2]);
        insert_screw_holes();
    }
}
module thermo_cap() {
    cylinder(h=therm_cap_h, d=therm_cap_d);
    translate([0,0,-6]) cylinder(h=6.1, d=therm_hole-0.5);
}
module heat_plate() {
    top=plate_boss_top - plate_z0;
    translate([0,0,plate_z0]) difference() {
        union() {
            translate([dock_c[0], dock_c[1], 0]) cylinder(h=hplate_t, d=plate_d);
            translate([dock_c[0], dock_c[1], hplate_t-.1])
                cylinder(h=top-hplate_t+.1, d=plate_boss_d);
        }
        for (i=[0:tube_n-1])
            translate([dock_c[0], dock_c[1], top-well_depth])
                rotate([0,0,tube_ang0+i*360/tube_n])
                    translate([tube_pcd/2,0,0]) cylinder(h=well_depth+.1, d=well_d);
        translate([dock_c[0]-cuv_well/2, dock_c[1]-cuv_well/2, top-well_depth])
            cube([cuv_well, cuv_well, well_depth+.1]);
        translate([dock_c[0], dock_c[1], (dock_integral==1 ? top : hplate_t)-10])
            cylinder(h=10.1, d=probe_d);
    }
}

// ---------------- LAYOUT ----------------
module layout(ex=0) {
    color("tan") body();
    color("peru") translate([0,0,-ex]) battery_cover();
    color("wheat") translate([0,0,ex*0.3]) bay_plate();
    color("gainsboro") translate([0,0,ex*0.4]) cuvette_holder();
    color("khaki") translate([hold_cx-tower_w/2, hold_cy+led_pl[0]/2, axis_z-led_pl[1]/2])
        rotate([90,0,-90]) led_bracket();
    color("khaki") translate([hold_cx+tower_w/2, hold_cy-sen_pl[0]/2, axis_z-sen_pl[1]/2])
        rotate([90,0,90]) sensor_bracket();
    color("darkorange") translate([0,0,ex*0.4]) heater_mount();
    color("seagreen") translate([0,0,ex*0.7]) electronics_mount();
    color("silver") translate([0,0,Hb+ex*1.5]) top_cover_printable();
    color("orange") translate([DOCK_X, DOCK_Y, Hb+cover_t-dock_t+ex*2.2]) cuvette_insert();
    color("gold") translate([therm_x, therm_y, Hb+cover_t-therm_cap_h+ex*2.2]) thermo_cap();
    color("lightgray") translate([0,0,ex*0.9]) heat_plate();
}

// ---------------- PRINT-ALL ----------------
module print_all() {
    gx = 260; gy = 240;
    translate([ 0*gx, 3*gy, 0]) body();
    translate([ 1*gx, 3*gy, 0]) top_cover_printable();
    translate([ 2*gx, 3*gy, 0]) cuvette_holder();
    translate([ 3*gx, 3*gy, 0]) bay_plate();
    translate([ 0*gx, 2*gy, 0]) battery_cover();
    translate([ 1*gx, 2*gy, 0]) heater_mount();
    translate([ 2*gx, 2*gy, 0]) electronics_mount();
    translate([ 3*gx, 2*gy, 0]) led_bracket();
    translate([ 0*gx, 1*gy, 0]) sensor_bracket();
    translate([ 1*gx, 1*gy, 0]) ten_tube_insert();
    translate([ 2*gx, 1*gy, 0]) cuvette_insert();
    translate([ 3*gx, 1*gy, 0]) thermo_cap();
    translate([ 0*gx, 0*gy, 0]) heat_plate();
    translate([ 1*gx, 0*gy, 0]) body_seating_feet();
}

// ---------------- SELECTOR ----------------
part = "heater_mount";

if (part == "layout")                 layout(0);
else if (part == "exploded")          layout(30);
else if (part == "print_all")         print_all();
else if (part == "body")              body();
else if (part == "top_cover_print")   top_cover_printable();
else if (part == "bay_plate")         bay_plate();
else if (part == "battery_cover")     battery_cover();
else if (part == "cuvette_holder")    cuvette_holder();
else if (part == "heater_mount")      heater_mount();
else if (part == "electronics_mount") electronics_mount();
else if (part == "led_bracket")       led_bracket();
else if (part == "sensor_bracket")    sensor_bracket();
else if (part == "ten_tube_insert")   ten_tube_insert();
else if (part == "cuvette_insert")    cuvette_insert();
else if (part == "thermo_cap")        thermo_cap();
else if (part == "heat_plate")        heat_plate();
else if (part == "seating_feet_preview") body_seating_feet();