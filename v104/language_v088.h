#ifndef RG_LANGUAGE_V088_H
#define RG_LANGUAGE_V088_H
#include "menu_v088.h"
#include <string.h>
/* Preferences: 0 = automatic, 1 = French, 2 = English. Windows LANGID primary French = 0x0c. */
static inline unsigned rg_language_effective(unsigned preference,unsigned langid){
 return preference==1||preference==2?preference:((langid&0x3ffu)==0x0cu?1u:2u);
}
static inline const char *rg_tr(unsigned language,const char *fr,const char *en){return language==1?fr:en;}
static inline const char *rg_language_name(unsigned preference,unsigned langid){
 if(preference==1)return "Français";
 if(preference==2)return "English";
 return rg_language_effective(0,langid)==1?"Auto (Français)":"Auto (English)";
}
static inline const char *rg_menu_label(unsigned lang,unsigned row){
 static const char *const fr[RG_MENU_COUNT]={"GRAPHICS PRESETS :","Reprendre","Format d'image","Résolution interne","Shader CRT","Intensité CRT","Grille CRT","Affichage","Volume","Service arcade / BIOS","Langue / Language","Réinitialiser","Quitter","Graphismes / Affichage","Contrôles","Retour","Périphérique","Touches clavier","Boutons manette","Gauche","Droite","Haut","Bas","Action 1","Action 2","Action 3","Start","Crédit / Select","Touches par défaut","Tampon audio","VSync (Vulkan)","Résolution shader multipasse"};
 static const char *const en[RG_MENU_COUNT]={"GRAPHICS PRESETS :","Resume","Aspect ratio","Internal resolution","CRT shader","CRT intensity","CRT grid","Display","Volume","Arcade service / BIOS","Language / Langue","Reset settings","Quit","Graphics / Display","Controls","Back","Device","Keyboard bindings","Gamepad bindings","Left","Right","Up","Down","Action 1","Action 2","Action 3","Start","Credit / Select","Default bindings","Audio buffer","VSync (Vulkan)","Multipass shader resolution"};
 return row<RG_MENU_COUNT?rg_tr(lang,fr[row],en[row]):"";
}
/* Existing CRT names stay tied to the real compiled shader/fallback status. */
static inline const char *rg_shader_text(unsigned lang,const char *s){
 static const struct {const char *old,*fr,*en;} map[]={
 {"Desactive","Désactivé","Off"},{"CRT doux","CRT doux","Soft CRT"},{"CRT net","CRT net","Sharp CRT"},
 {"CRT Courbe","CRT courbe","Curved CRT"},{"CRT leger","CRT léger","Light CRT"},
 {"EasyMode doux","EasyMode doux","EasyMode Soft"},{"Lottes Courbe","Lottes courbe","Lottes Curve"},
 {"CRT doux (interne)","CRT doux (interne)","Soft CRT (internal)"},
 {"CRT RGB (interne)","CRT RGB (interne)","CRT RGB (internal)"},
 {"CRT net (interne)","CRT net (interne)","Sharp CRT (internal)"},
 {"Shadow Mask (interne)","Shadow Mask (interne)","Shadow Mask (internal)"},
 {"CRT Courbe (interne)","CRT courbe (interne)","Curved CRT (internal)"},
 {"CRT Glow (interne)","CRT Glow (interne)","CRT Glow (internal)"},
 {"CRT leger (interne)","CRT léger (interne)","Light CRT (internal)"},
 {"CRT Mini (interne)","CRT Mini (interne)","CRT Mini (internal)"},
 {"Composite analogique","Composite analogique","Analog composite"},
 {"S-Video analogique","S-Video analogique","Analog S-Video"},
 {"Scanlines pures","Scanlines pures","Scanlines only"},
 {"Vulkan Slang multipasse","Vulkan Slang multipasse","Multipass Vulkan Slang"},
 {"EasyMode (fallback)","EasyMode (secours)","EasyMode (fallback)"},
 {"Vulkan interne","Vulkan interne","Internal Vulkan"},
 {"CRT inactif (secours)","CRT inactif (secours)","CRT inactive (fallback)"},
 {"Vulkan (initialisation)","Vulkan (initialisation)","Vulkan (initializing)"},
 {"CRT OFF","CRT désactivé","CRT OFF"}};
 for(unsigned i=0;i<sizeof map/sizeof map[0];++i)if(strcmp(s,map[i].old)==0)return rg_tr(lang,map[i].fr,map[i].en);
 return s;
}
#endif
