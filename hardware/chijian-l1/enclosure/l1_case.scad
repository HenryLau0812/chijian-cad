// ChiJian L1 Rev A-CN: adjustable prototype, mm, not final production fit
part="tray"; // tray / lid / assembly
$fn=48;
W=68; L=140; H=32; wall=2.6; floor=3; lid=3;
corner=4; screw_x=6; screw_y=6; boss_d=8; pilot_d=2.7;
// Verify every actual part before print; no beam-specific apertures.
// Open optical bay accommodates a complete module face, no added optics.
optic_x=34; optic_w=30; optic_z=3.5; optic_h=20;
oled_x=34; oled_y=69; oled_w=24; oled_h=14;
key_d=12.2; key_x=52; measure_y=90; cal_y=113;
arm_x=11; arm_y=55; arm_d=6.2; // CAX MTS202 M6 panel bushing; print fit coupon first
rear_x=21.5; rear_w=15; rear_z=3; rear_h=12;
feed_x=49; feed_w=11; feed_h=10;
module_xy=[19.5,3]; module_size=[29,50,15];
pcb_xy=[8,96]; pcb_size=[27,41,14]; // 25.4 x 38.91 mm PCB plus clearance; rear USB aligned
module_gap=.6;
module rounded(w,l,h,r){
  linear_extrude(height=h) hull() for(x=[r,w-r],y=[r,l-r])translate([x,y])circle(r=r);
}
module bosses(){
  for(x=[screw_x,W-screw_x],y=[screw_y,L-screw_y])
    translate([x,y,floor-.1])cylinder(h=H-floor+.1,d=boss_d);
}
module pads(x,y,w,l){
  // Supports with tie slots beside board; strap across non-sensitive board areas.
  for(a=[x,x+w-4],b=[y,y+l-5])translate([a,b,floor-.1])cube([4,5,2.5]);
}
module slots(x,y,w,l){
  for(a=[x-3,x+w+.5],b=[y+9,y+l-10])
    translate([a,b,-1])cube([2.5,5,floor+2]);
}
module tray(){
  difference(){
    union(){
      difference(){rounded(W,L,H,corner);translate([wall,wall,floor])rounded(W-2*wall,L-2*wall,H,1.5);}
      bosses();
      pads(module_xy[0],module_xy[1],module_size[0],module_size[1]);
      pads(pcb_xy[0],pcb_xy[1],pcb_size[0],pcb_size[1]);
    }
    // front module face: wide open bay, not a lens or beam-shaping device
    translate([optic_x-optic_w/2,-1,optic_z])cube([optic_w,wall+2,optic_h]);
    // Rear access openings, align with actual connector and strain relief.
    translate([rear_x-rear_w/2,L-wall-.5,rear_z])cube([rear_w,wall+2,rear_h]);
    translate([feed_x-feed_w/2,L-wall-.5,rear_z])cube([feed_w,wall+2,feed_h]);
    for(x=[screw_x,W-screw_x],y=[screw_y,L-screw_y])translate([x,y,floor+1])cylinder(h=H,d=pilot_d);
    slots(module_xy[0],module_xy[1],module_size[0],module_size[1]);
    slots(pcb_xy[0],pcb_xy[1],pcb_size[0],pcb_size[1]);
  }
}
module top(){
  difference(){
    rounded(W,L,lid,corner);
    for(x=[screw_x,W-screw_x],y=[screw_y,L-screw_y])translate([x,y,-1])cylinder(h=lid+2,d=3.3);
    translate([oled_x-oled_w/2,oled_y-oled_h/2,-1])cube([oled_w,oled_h,lid+2]);
    for(y=[measure_y,cal_y])translate([key_x,y,-1])cylinder(h=lid+2,d=key_d);
    translate([arm_x,arm_y,-1])cylinder(h=lid+2,d=arm_d);
  }
}
if(part=="tray")tray();
else if(part=="lid")top();
else if(part=="assembly"){color("dimgray")tray();translate([0,0,H])color("lightgray")top();}
