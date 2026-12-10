/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef MS_INSTALL_LAYOUT_H
#define MS_INSTALL_LAYOUT_H
#define MS_INSTALL_END 0xff000u
#define MS_INSTALL_MARKER 0xfe000u
#define MS_INSTALL_TAG "MASHINA-SYNTH-MSD5-CLEAN-0001"
#define MS_INSTALL_READY "MASHINA-SYNTH-MSD5-READY-0001"
#define MS_INSTALL_IN(o,n,l,h) ((o)>=(l)&&(o)<(h)&&(n)>0&&(n)<=(h)-(o))
#define MS_INSTALL_DATA(o,n) (MS_INSTALL_IN(o,n,0x97000u,0xe0000u)||MS_INSTALL_IN(o,n,0xe5000u,0xe8000u)||MS_INSTALL_IN(o,n,0xfc000u,0xfe000u))
#define MS_INSTALL_PAYLOAD(o,n) (MS_INSTALL_IN(o,n,0x4000u,0x93000u)||MS_INSTALL_DATA(o,n))
#define MS_INSTALL_RECORD(o,n) (MS_INSTALL_IN(o,n,0xe4000u,0xe5000u)||MS_INSTALL_IN(o,n,0xe8000u,0xe9000u))
#endif
