// native: channels made for native speakers, with starter video IDs. channels/seed: teachers' lessons (off by default).
// To add a language: copy one block, change the key, and it appears in the switcher.
const LANGS = {
es: {
  name: 'Español', cc: 'es', hl: 'es', region: 'MX',
  topics: ['comedia', 'comida callejera', 'entrevista en la calle', 'viajes', 'historias', 'curiosidades', 'fútbol', 'recetas', 'bromas', 'tecnología', 'animales', 'vida diaria', 'ciencia', 'cine', 'opinión'],
  native: [
    {id: 'UCoGDh1Xa3kUCpok24JN5DKA', name: 'enchufetv', ids: 'N4i4Er_VkGs bLZGnjMvp4A 5013A00nmOc V9SqhbQabNQ 4MwVBBRHOmU jmv4HOskhws jJZ3cf28oGo 06srnZyJiaw WTO7fMd6lY4 iRK6OvDtWOQ Mc00T-AaBK8 MgTr6czb8Fw wA5GFs_Uods 8K9aciq1qj4 LvnBW_L1OB0 wHvgkAjfOlU NMWfH0PHnn8 xzMG9JIQfxU iTj5qAmDi2M iGo_A6081ww kDxxOADqNqM OZZwctyyFHI SUHfFoDO3dE 3rWi6u8uy90 90vcVHR3ccw lpIU35RDnTM fwwPYXPHYH8 GkstPAz02bQ qztxrvSsR9Q Elk5OfoiQho M4Zeqoze4MU PLtqcUpVuLg 5k-pAK-0ZZg uvY2Z9SbQhk E_5jemUvyAM q0ABguFtzW8 jBVi-Brtyis ttoZXG9EVxo tX952sPJ8Mg 8JDB034k1ow C0s03XhM5G8 NU2kJdY9Img PtyzTcibKtM Jcx6G_DNCNo xNiqN-Ey3_A 90FnSiklVrM lwObVBlyA0Y v7E5eyjubAA'},
    {id: 'UCECJDeK0MNapZbpaOzxrUPA', name: 'Luisito Comunica', ids: 'sB7_12URgFU NVGFlt_yMTk nkL0v0Pm4SQ hVATQ8iib4Q yit_GRcTEpY JwfGQDBwAKE s4X8yiAqCjg 62hbOPhufkM uiX-8X-e61w AJxl64MnZcw WtDTQPhQAOw A-zdVAUywGI PujnjpXb0bQ gNMaN9__HDY F8j_VnEiG3w T8zzjEm8R5A P4Gv8GYaevU b8kvL_hoHy4 Js3I8FHxic4 UkTum0CfGRo aKgoSvaytns 8Z5fvM9BrX4 fj0oFJVxXqY pphAa1l7Z2U mSCw62GJclk rkc0B6ue9c8 7godoItuG_Q e9p2dUuXVIw Zkowom3IA_c 10xAtKflK9Q a9pq_afzzI8 ATRdZh59xsY AiXMnjCo_sU Op9ynNjBbGU Zh6kAWTGQ0s PAjZE9CdSnY cQfBsHI0V5Q Bl06vBMQEn4 17mshWki55Y Xw3kMzkULhc af0XYsxAAwE IT062Wj9Z2Q TEG38kC14H8 vaPRmU5ynMI P_OatKgVqJI Q7L0RKkf6gU X8D7xGO3Fao ePZsTo-ENdI zUIOVxhVN2U XytUqA9-5t8'},
    {id: 'UCbdSYaPD-lr1kW27UJuk8Pw', name: 'QuantumFracture', ids: 'Awga9h_noS8 l_GDSi8HwJM 73p0-r5ce9Y DMvkDOb7l6s vBtsVyzo0nc FlinERsG1DE HnKLCNuTUp0 W5njfcjX8VE cCYS8zdhx1M xQb1QDc0FAs za8hw7ujDpU WPyJlIsp89c DXJp8uu3RFo 58oeZaiyE54 Ej9sig7wo6s TMV1KsHkinQ ajku0JNNvCA FDa2gXsCAdk 4gMCqdTfPA8 DqKbQk8iavc iMLjq6RBttQ I-ia96Tps5I 3-yBiHlKkNY u9BfqMYEEyc xVxFD4ItWu0 DA9peMUaplc 8I_JL1PjwRs QIfLKD2PPLs APpzjFNXUP8 L4P3TYjPLVs DIQK9IQu7qw BeVU8Mx4LcA 0KmoG6WoWSc K3CZtF0_dfY GVTpB66o4hI U-0_jRye43I jRLXiOUYpqE fEaBoPSZd9o zbLEaawfbZ4 D1meBDEcPho PzQXEN665AM DTLNT6Iy8LY o3IT5bXCGJE LQXxbFwIaLU jnxO1-jJEeQ SWCD2ul4dOc ojQR9DnBGVo lEQrnrSUFHA'},
    {id: 'UCJjyyWFwUIOfKhb35WgCqVg', name: 'De mi Rancho a Tu Cocina', ids: 'xEX8l1eXkL0 B4mHty-cGAM tLZRFfQbyVE zqX89tm4SqY UhvLJuP1yzE pDQa88foj54 pmENk2eHPVo kksG10VzY1k zrrvUzKe2Zg eA8UoiCQvTo aOYa2g5fsMg ScNAAfOY1tg vnp1ptmOJog CAQtlUj3mVw 1X-lYKH89n0 WK4vEimlydk zUSeuXPsoaY 0EKxMNPYk58 YPJdcAiSryc qz41oqxtCE0 wxTZ1gVKrSo NFNY8PUwwak bJPFy7gf_WY zOo3bX2HsJw xR7c6W6ohac 7mHtMgbVcPo 8uyIhRMvGNo ErHVQuMVPF0 4dFZ7dSbeTY 3HP_06G_P3c'}
  ],
  channels: [
    {id: 'UCouyFdE9-Lrjo3M_2idKq1A', name: 'Dreaming Spanish'},
    {id: 'UCjnIhuq24374DetprE-6dQg', name: 'Spring Spanish'},
    {id: 'UClSd_O2_IqGmmo_lbtJ1uJw', name: 'Spanish Around'}
  ],
  seed: {
'Dreaming Spanish': `fo0I1ApJG80|Day off tomorrow
Wm3NhuPFAGI|Nobody understands me
cnK8whYJV9E|When your friend is brutally honest
bNNLTrOmTak|What do you mean you don't have coffee??
kOSgBjxpM7A|How to ask for Wi-Fi in Spanish
0lGP6C-adr0|Her fortune foretold perfectly
9LnxH5TGtGw|"Everything will be fine"
_wKvdorxXLY|Oh do you now?
EAriY_Eu0ok|I have good news and bad news
_VJxMohuLqU|Love advice from a fortune teller
8I0KF5Y6nwc|Having a Spanish teacher as a friend
ibpYTDuT3Fc|It always works
CVmvUPA_AK8|You're dead either way
pAOUCig3tRY|How to get a FREE dinner
eTqTwetfegU|Didn't see that coming
Vl8o04O6zHg|Don't call me señora
pTablklvmTM|Dating: Month 1 vs Year 5
hVZqmdtCjaM|How to say "period" in Spanish
AYsvGvpo558|ChatGPT be like
QtG5hqr6kMU|"I live a totally offline life"
uYOzAOEolNc|Can I buy a burger with cheese?
pAoFuYEekOs|Tu amiga después de una semana en EEUU
6EbNHB2aiuA|How to ask for directions in Spanish
pNImJAnnsAI|How to order pizza for your crazy friends
R_bB8BfyMYs|How to order coffee in Spanish
DTZTtgFlwHw|How to reclaim your seat at the restaurant
A1vcilIIsqA|How to flirt in Spanish
OxbWJtqw5eY|Conditional love
YpvnJva1Zk8|Numbers in Spanish
dsHQ-h_XTjQ|How to get a FREE drink
YAl_qjY5d1o|How to get your Latino dad to say yes
ImIlt5KKM-s|How to order GREAT tapas
8ADe6F-HaDE|How to ask for the time
rKEP7QBaGnI|How to call hotel reception
9UKaKlW7_Tk|Is there a doctor in the room??
lNVYNvMfqFM|What to do when you get robbed
e-0jKC_LLXg|Who pays on a date?
-GGtR6IC10k|Is there a pickup line that actually works?
FOv5WYrQPhQ|How to ace an interview
NqeQRPoVu4E|How to get robbed
Q6WG9w1pWwE|How to get through customs
I6xkulS_zgE|How to shop for clothes`,
'Spring Spanish': `PfrRIJaAoMY|Acting offended with PERDÓN & DISCULPA
FJwZjlk9-dI|Conjugating COMER in the Present Tense
AEEqsryvLcQ|How to Ask for Forgiveness in Spanish
OdTikZuNUVE|YO TENGO vs I AM: What's the Confusion?
tNeRLnf8exA|Comparing Spanish of 3 Countries
XZ8woft19YI|5 Alternatives to DE VERDAD
pscmeBLVvKw|5 Alternatives to ME LLAMO
xrTe0pnkqEs|Spanish SLANG with LLEVAR (from Venezuela)
9Mxw-mluQqE|DAR in the Present Tense
h2ILufZc7GE|How to Apologize correctly in Spanish
aiM5ovR1cYE|How to use YA with TIME
TfEHJ4PEf7I|DON'T Translate EXCITED Literally
g2fS_3kVcOQ|5 Spanish Chunks to sound like a Latino
_JvG5g_cuQg|Remember Spanish Words with this Trick!
kud6PAO00h4|EASY TRICK to MEMORIZE Spanish ARTICLES
jg17R7gZTNk|Spanish WITHOUT Grammar OR Vocabulary!
VdWgFSDJBIA|Do you know these 5 Spanish Words?
52sC9gpl2h0|5 Slang Terms to Sound like a Mexican
o9qcimgjgXI|3 SERIOUS Mistakes when LEARNING Spanish
EQMnAXKLhtE|Can you spot the 3 MISTAKES?
erSFkUqYetA|EL or LA? Guess the article!
iN8t0HmXidw|5 Spanish Survival Phrases in 60 Seconds
0ZcLZ71vfCQ|5 Spanish Greetings in 60 Seconds
l2MmEVS-jZQ|3 Tips to learn Spanish in 60 Seconds
7T-zo5WE5MU|5 Mistakes in Spanish in 60 Seconds
TSbs1kJhLqI|Test your Spanish in 60 Seconds!`
  }
},
zh: {
  name: '中文', cc: 'zh', hl: 'zh-TW', region: 'TW',
  topics: ['搞笑', '街頭美食', '街頭採訪', '旅遊', '故事', '冷知識', '日常生活', '做菜', '寵物', '科技', '情侶', '職場', '電影', '校園', '脫口秀'],
  native: [
    {id: 'UC6FcYHEm7SO1jpu5TKjNXEA', name: '這群人 TGOP', ids: 'rt0U1WEn418 wrvXtGUqp-0 OIoEgewIOhI 3cvxXtQmIck qMpSm7WkyZE P9iA9aDd6Is 6ANoG7mzmoQ v7jUowk1k0Y z7idBPLNENQ cs7HrHYWo1c mU6ajQcQnKE Qd_cxA3qDjM I3J-yWsaI14 8sxda-aTXlw SMYyvF6Yhx8 TDoEdMcKinE vT9cOxp1uM8 fQHmgTkib24 gqlAF_FyIVo a4JgXxejuwg tc8gWDxWxOc ilCbUCSmafo y7hJy4dEmRA 6AT02yCPQOA wpkCiORegEA zuqV33dH4Uk m00Acd0e09A i7J-0QimsyQ SyMyCkZbF6Q NfFij0xZHlw lDN1f3j5HdI yBi5-IfpQV0 ZiqyhCQS35g H8BfNfhNUDU WQrMUvroawo dWp_jEa4g2I TzSbGqJJm_M ukLFQccSqMU lXfTMR-a9is Q4nqcyskRxw 9PoFXM_9lR0 0beWZv3uAMQ x5ibodTghac UH3dDd2z-6E vGsplhOykxE nVmALYQxSRE 10ttnkR9YI8 pZHPCq37YB0 FhqDNPJpt9A jGW2FLbvup0 6c9bNJGPBGc _Vk-x40XvQI ll_QplHWl4I v7b3evVeq20 Rlbkd-hQi_g g312lhsTQhA MEfUMrNlz8s bIPFA-e9UIk 8nZpk2ECTOc o0ajDXsyU68 enIVd6jV96Y PbBQPyKr8gE sXBeJ3dS2jk UtTuIgdJggw dMg1lwFfpRg mYUu80TkJ7w MVw3H9bP3bk 9XcVwGZ5K6Y SAFdOXw9pXU 17BmAhO5Ug0 pXl9SYjXcnU FayYLQ4EXBU B_oR8_Io0KY f7VUCxl2X0k KXZc-qdIIt4 GhbCiH2ZINw xfLVv7c7jFQ N_PoJBrTRqQ'},
    {id: 'UCQG_fzADCunBTV1KwjkfAQQ', name: '滇西小哥 Dianxi Xiaoge', ids: 'Dl1_aciUYwc G5uLfrCIbbk 0_if8AeMe3I nz0-uKYtvxo HQr3UtskUN0 OKGKV443Nco jtLWISv4hls g7V0VETz_TU fn4bQ_bIMjg TPn3Qiy7hJ4 ekhXxNGlrOM 52VrAF8KQ6U M65HbtRAwLA knl3JGHCWpg NNDCHoZ1DXw o-uSD0rHyTY iAoEG40ja4s LpetdSjUMBc 3L84-BmpbQg jaa1qGzrcTs dmFHRJ1AO6U -JaOTKYEQcY EFo7emSrZNM mWQarI16nFM VPDNYVUkSaw wCj0J6ThEgc S0hiHKksv_c LfK63_v6eok MPaxXB3Cim4 vkNbR8kVWuk bwxSs5-nknw sQ4F2LA3X1o 1338Ql9l5J4 In-Oplzr6y0 S0pd13KdwYw nPFJCH3iZUE VE6DnvXLyCU jUhhd6VDi6Q d0Lfkg2ScHw FuAAdvsmvus GtzGMcBgaJo HHXbvhEtXB4 aUpy7q5MpR8 08j_PtF9nCk owty-KCF8GI'}
  ],
  channels: [
    {id: 'UC_Aiv9xguPQxZ6msnNoz3HQ', name: 'ShuoshuoChinese说说中文'},
    {id: 'UCC_fdR7zZ_5SU--xuOrEdKw', name: 'Grace Mandarin Chinese'}
  ],
  seed: {
'ShuoshuoChinese说说中文': `LSJl-KpN5ds|Your Chinese idiom of today
aWZeUrmckv0|You are a villain but your Chinese is HSK1
qtK9H1_wLTU|A not very useful word of today
9y6IBA_SuVM|Your Chinese word of the day
0KEU-ZmSamc|Your Chinese word of the day
-e6T72g9KUc|Chinese character is so interesting!
QRhcG--llww|Chinese idiom in 2 minutes
xgsLoz9h_QY|Can you find the object I said?
LnTuSgom20s|If you understand this, your Chinese is amazing!
-zOC9unRyk4|Speak Chinese with me
ohPVz6O4nRw|Chinese writing textbook vs real life
fZQWu8sgQS8|Speak Chinese With Me
2P3N-dosS6s|Repeat what I say and copy my rhythm
8NitEzVn8gE|I bet you can't find all three mistakes
jlK_DaO3Gus|How Chinese people interpret yì diǎndiǎn
5Aup673h92c|Does anyone understand what I am saying?
8NMA_xMRzHw|A quick question you may get wrong
f4b43fcdsrQ|Two slang words Chinese people use all the time
RoFE1y9CMYc|This was so embarrassing…
r0hH86O3NZA|A useful and interesting Chinese phrase
G4gv0Z9wrwU|How do Chinese people do small talk?
hOykoalvXYI|Test if you understand this word
83v5XIpPwAE|I bet you don't know this word…
IjXqqV4j4ME|Super easy & super useful Chinese in 1 minute
rMyD_MsAKXg|Can you get the joke?
pzSMQptOGy4|Your Chinese Word for Today
XrGs80eXK_c|A phrase that makes you sound smart immediately
BEA7qj5r0u4|From 1–10, how well do you understand this?
Tm8RtPo0EEw|Chinese characters are so amazing! 神奇的汉字
R9E2tOIuEIo|Finger names in Chinese
HrBO1MT2O-k|How well can you recognize Chinese characters?
ZsFow9qThyY|Learn Chinese through this 1 minute travel vlog
sF5Lo725o-M|This is the cutest thing ever!
WRs5KExNCFw|Which word do you hear?
uqj9fW0Noko|Positive and negative emotions in Chinese
swEvxeni_jE|Do you know these Chinese adverbs of degree?
CYgNc_lTFWY|Can you say the opposite words?
Lpf0hbiv1jg|When you lied on your resume about Chinese
FSIPeky_9iE|When you hear your target language in public
xrvk8opp_GA|Pronunciation Challenge
MnAAsqTEPxE|Which tone did you hear? Tones challenge
k5iRuqTobmU|Can you tell the right tones?
b34pdPbN6WY|Can you recognize these characters?
vF1SlpDLxNw|Can you tell the right tones?
BgbRLVcf2dc|Can you understand FAST CHINESE?
-Xw5KaE6QAY|"How often do you …" in Chinese
rB5KEfS9Dq4|Different uses and tones of 好 hǎo
v6rBpE5mha8|"Jealous" is such a hard word in Chinese!
Xxs_52xfXvM|You are in trouble if you mispronounce these`,
'Grace Mandarin Chinese': `S51uZDifXuc|The TRUTH About Tones in Spoken Chinese
P6dLHHtJGDw|Fix Chinese Pronunciation in 1 Min: Xué
-e1t4U-gUAE|Why Characters Aren't as Hard as You Think
6WdKM1dKOj0|Phrases Natives use ALL THE TIME (part 1)
5xdWdROm5sU|How Chinese Uses Tones to Show Emotion
4QpIAK6Upkk|10 Popular Chinese Slang Words (Part 1)
Hhw1H1uTN4c|Tones: The Part Textbooks Don't Teach
lADgx7zG3zA|Can You Understand Plastic Mandarin?
X6ib9R22eT4|Am I Hearing Chinese Tones Wrong?
qiAw-cIa62g|Which Chinese Accent Do You Have?
Jr7IvVoegf8|How FAST Chinese Sounds
j5EtSUqLAZA|Sounds that Chinese Speakers Make
TNzqUSpnPVs|How to Express "Some" in Chinese
wEuttYp4n8U|How to Pause Like a Native
L1t2A4CRgVs|Chinese Tone Quiz: Can You Hear the Difference?
cHWiZQUA1Qs|Don't mix up Chinese Tones!`
  }
}
};
