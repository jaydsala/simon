#ifndef DISPLAY_MACROS_H
#define DISPLAY_MACROS_H

/* Digit 2 (right) Q->segment mapping */
#define DIGIT2_Q_E  (1u << 0)  // Q0 -> E2
#define DIGIT2_Q_D  (1u << 1)  // Q1 -> D2
#define DIGIT2_Q_C  (1u << 2)  // Q2 -> C2
#define DIGIT2_Q_G  (1u << 3)  // Q3 -> G2
#define DIGIT2_Q_B  (1u << 4)  // Q4 -> B2
#define DIGIT2_Q_A  (1u << 5)  // Q5 -> A2
#define DIGIT2_Q_F  (1u << 6)  // Q6 -> F2
#define DIGIT2_Q_DP (1u << 7)  // Q7 -> DP2

#define DIGIT2_PATTERN_EF   (DIGIT2_Q_E | DIGIT2_Q_F)
#define DIGIT2_PATTERN_BC   (DIGIT2_Q_B | DIGIT2_Q_C)
#define DIGIT2_PATTERN_8    (DIGIT2_Q_A|DIGIT2_Q_B|DIGIT2_Q_C|DIGIT2_Q_D|DIGIT2_Q_E|DIGIT2_Q_F|DIGIT2_Q_G)
#define DIGIT2_PATTERN_G    (DIGIT2_Q_G)
#define DIGIT2_PATTERN_OFF  (0u)

/* Digit 1 (left) Q->segment mapping */
#define DIGIT1_Q_E  (1u << 0)  // Q0 -> E1
#define DIGIT1_Q_D  (1u << 1)  // Q1 -> D1
#define DIGIT1_Q_C  (1u << 2)  // Q2 -> C1
#define DIGIT1_Q_G  (1u << 3)  // Q3 -> G1
#define DIGIT1_Q_B  (1u << 4)  // Q4 -> B1
#define DIGIT1_Q_A  (1u << 5)  // Q5 -> A1
#define DIGIT1_Q_F  (1u << 6)  // Q6 -> F1
#define DIGIT1_Q_DP (1u << 7)  // Q7 -> DP1

#define DIGIT1_PATTERN_EF   (DIGIT1_Q_E | DIGIT1_Q_F)
#define DIGIT1_PATTERN_BC   (DIGIT1_Q_B | DIGIT1_Q_C)
#define DIGIT1_PATTERN_8    (DIGIT1_Q_A|DIGIT1_Q_B|DIGIT1_Q_C|DIGIT1_Q_D|DIGIT1_Q_E|DIGIT1_Q_F|DIGIT1_Q_G)
#define DIGIT1_PATTERN_G    (DIGIT1_Q_G)
#define DIGIT1_PATTERN_OFF  (0u)

/* aliases */
#define DISP_PATTERN_EF_LEFT  DIGIT1_PATTERN_EF
#define DISP_PATTERN_BC_LEFT  DIGIT1_PATTERN_BC
#define DISP_PATTERN_EF_RIGHT DIGIT2_PATTERN_EF
#define DISP_PATTERN_BC_RIGHT DIGIT2_PATTERN_BC

#endif // DISPLAY_MACROS_H