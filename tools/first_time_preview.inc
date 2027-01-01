#ifdef HQ_LAYOUT_PREVIEW
// Design proposals only, compiled into desktop renders, never into the WUHB.
void Ui::firstTimePreview(int step){
 pump();beginTouch("first-time-proposal");backdrop();header("");
 text(regular18_,"FIRST-TIME SETUP  /  DESIGN PROPOSAL",64,115,accentColor(),1152);
 const char* labels[]={"Check your game","Choose your content","Ready to install"};
 for(int i=0;i<3;++i){const int x=64+i*394;roundRect({x,157,366,4},2,i<=step?accentColor():PanelBorder);text(bold20_,std::to_string(i+1)+"  "+labels[i],x,177,i==step?White:Muted,366);}
 if(step==0){
  text(bold38_,"Let's get you ready to play.",64,237,White,1152);
  text(regular22_,"HQ found Black Ops II. We'll handle the destination and guide you through the rest.",64,294,LightText,1152);
  quietPanel({64,349,550,191});text(bold28_,"Your Wii U is ready",88,371,White,500);
  const char* checks[]={"Black Ops II found on USB","Official update v128 installed","English game folder detected"};
  for(int i=0;i<3;++i){checkmark({90,424+i*32,18,18},Green);text(regular18_,checks[i],122,421+i*32,LightText,465);}
  quietPanel({642,349,574,191});text(bold28_,"Opted to predownload the ZIPs?",666,371,White,526);
  wrapped(regular22_,"HQ downloads directly by default. Predownloading is optional: put the ZIPs on your SD card and HQ will use them to save time.",{666,420,526,100},LightText);
  text(regular18_,"Recommended: keep Auto unless you use a different game installation.",64,565,Muted,710);
  primaryAction({817,557,399,70},"Continue to content",true);text(regular18_,"Change detected game / storage",64,611,LightText,700);
 }else{
  text(bold38_,"Everything is ready. One last check.",64,237,White,1152);
  text(regular22_,"Core and the packs you chose install together. Language files are applied afterward.",64,294,LightText,1152);
  quietPanel({64,346,730,237});text(bold28_,"Your installation",88,368,White,682);
  const char* names[]={"Unbound Core","DLC 1: Revolution + DLC 2: Uprising","DLC 3: Vengeance + DLC 4: Apocalypse"};
  for(int i=0;i<3;++i){checkmark({91,425+i*44,19,19},accentColor());text(regular22_,names[i],124,420+i*44,LightText,640);}
  quietPanel({822,346,394,237});text(bold28_,"USB  /  English",846,368,White,346);
  text(regular18_,"Official update v128 is ready",846,421,Green,346);
  text(regular18_,"Download  6.4 GB",846,464,LightText,346);
  text(regular18_,"Estimated time  ~45 min",846,507,LightText,346);
  text(regular18_,"You can play Supply Run or hide it during setup.",64,613,Muted,710);
  primaryAction({817,591,399,58},"Install everything selected",true);
 }
 footer({{"A","Continue"},{"B","Back"}});present();
}
#endif
