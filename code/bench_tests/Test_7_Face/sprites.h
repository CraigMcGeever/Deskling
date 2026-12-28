// GENERATED from OLED_Face_Simulator.html by gen_assets.js. Do not edit by hand:
// change the simulator and regenerate instead.
// Small pixel-art decorations, pixel-for-pixel the simulator's SPRITE_ART.
// XBM layout (the same as u8g2.drawXBM): one row after another, each row
// padded to whole bytes, least significant bit = leftmost pixel.
#pragma once
#include <stdint.h>

namespace face {

struct Sprite {
    uint8_t w;
    uint8_t h;
    const uint8_t *bits;
};

// heart5 (5x4)
//    # # 
//   #####
//    ### 
//     #  
static const uint8_t heart5_bits[] = { 0x0a, 0x1f, 0x0e, 0x04 };

// heart7 (7x6)
//    ## ## 
//   #######
//   #######
//    ##### 
//     ###  
//      #   
static const uint8_t heart7_bits[] = { 0x36, 0x7f, 0x7f, 0x3e, 0x1c, 0x08 };

// tear (3x4)
//    # 
//   ###
//   ###
//    # 
static const uint8_t tear_bits[] = { 0x02, 0x07, 0x07, 0x02 };

// sweat (5x6)
//     #  
//     #  
//    ### 
//   #####
//   #####
//    ### 
static const uint8_t sweat_bits[] = { 0x04, 0x04, 0x0e, 0x1f, 0x1f, 0x0e };

// sparkleSmall (5x5)
//     #  
//     #  
//   ## ##
//     #  
//     #  
static const uint8_t sparkleSmall_bits[] = { 0x04, 0x04, 0x1b, 0x04, 0x04 };

// sparkleBig (7x7)
//      #   
//      #   
//     ###  
//   ### ###
//     ###  
//      #   
//      #   
static const uint8_t sparkleBig_bits[] = { 0x08, 0x08, 0x1c, 0x77, 0x1c, 0x08, 0x08 };

// z4 (4x4)
//   ####
//     # 
//    #  
//   ####
static const uint8_t z4_bits[] = { 0x0f, 0x04, 0x02, 0x0f };

// z5 (5x5)
//   #####
//      # 
//     #  
//    #   
//   #####
static const uint8_t z5_bits[] = { 0x1f, 0x08, 0x04, 0x02, 0x1f };

// z6 (6x6)
//   ######
//       # 
//      #  
//     #   
//    #    
//   ######
static const uint8_t z6_bits[] = { 0x3f, 0x10, 0x08, 0x04, 0x02, 0x3f };

// question (5x8)
//    ### 
//   #   #
//       #
//      # 
//     #  
//     #  
//        
//     #  
static const uint8_t question_bits[] = { 0x0e, 0x11, 0x10, 0x08, 0x04, 0x04, 0x00, 0x04 };

// anger (9x9)
//     #   #  
//     #   #  
//   ###   ###
//            
//            
//            
//   ###   ###
//     #   #  
//     #   #  
static const uint8_t anger_bits[] = { 0x44, 0x00, 0x44, 0x00, 0xc7, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xc7, 0x01, 0x44, 0x00, 0x44, 0x00 };

// angerSmall (7x7)
//    #   # 
//   ##   ##
//          
//          
//          
//   ##   ##
//    #   # 
static const uint8_t angerSmall_bits[] = { 0x22, 0x63, 0x00, 0x00, 0x00, 0x63, 0x22 };

// blush (10x4)
//      #  #  #
//     #  #  # 
//    #  #  #  
//   #  #  #   
static const uint8_t blush_bits[] = { 0x48, 0x02, 0x24, 0x01, 0x92, 0x00, 0x49, 0x00 };

// note (5x6)
//     #  
//     ## 
//     # #
//     #  
//   ###  
//   ###  
static const uint8_t note_bits[] = { 0x04, 0x0c, 0x14, 0x04, 0x07, 0x07 };

// notes (7x5)
//     #####
//     #   #
//     #   #
//   ### ###
//   ### ###
static const uint8_t notes_bits[] = { 0x7c, 0x44, 0x44, 0x77, 0x77 };

// bell (7x7)
//      #   
//     ###  
//    ##### 
//    ##### 
//    ##### 
//   #######
//      #   
static const uint8_t bell_bits[] = { 0x08, 0x1c, 0x3e, 0x3e, 0x3e, 0x7f, 0x08 };

// dot2 (2x2)
//   ##
//   ##
static const uint8_t dot2_bits[] = { 0x03, 0x03 };

// dot3 (3x3)
//    # 
//   ###
//    # 
static const uint8_t dot3_bits[] = { 0x02, 0x07, 0x02 };

// dot4 (4x4)
//    ## 
//   ####
//   ####
//    ## 
static const uint8_t dot4_bits[] = { 0x06, 0x0f, 0x0f, 0x06 };

enum SpriteId : uint8_t {
    SPR_HEART_5 = 0,
    SPR_HEART_7,
    SPR_TEAR,
    SPR_SWEAT,
    SPR_SPARKLE_SMALL,
    SPR_SPARKLE_BIG,
    SPR_Z_4,
    SPR_Z_5,
    SPR_Z_6,
    SPR_QUESTION,
    SPR_ANGER,
    SPR_ANGER_SMALL,
    SPR_BLUSH,
    SPR_NOTE,
    SPR_NOTES,
    SPR_BELL,
    SPR_DOT_2,
    SPR_DOT_3,
    SPR_DOT_4,
    SPRITE_COUNT
};

static const Sprite SPRITES[SPRITE_COUNT] = {
    { 5, 4, heart5_bits },
    { 7, 6, heart7_bits },
    { 3, 4, tear_bits },
    { 5, 6, sweat_bits },
    { 5, 5, sparkleSmall_bits },
    { 7, 7, sparkleBig_bits },
    { 4, 4, z4_bits },
    { 5, 5, z5_bits },
    { 6, 6, z6_bits },
    { 5, 8, question_bits },
    { 9, 9, anger_bits },
    { 7, 7, angerSmall_bits },
    { 10, 4, blush_bits },
    { 5, 6, note_bits },
    { 7, 5, notes_bits },
    { 7, 7, bell_bits },
    { 2, 2, dot2_bits },
    { 3, 3, dot3_bits },
    { 4, 4, dot4_bits },
};

}  // namespace face
