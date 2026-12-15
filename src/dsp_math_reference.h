/* Arithmetic and external bus helpers adapted from MAME 0.289 TMS57002.
   Copyright Olivier Galibert; BSD-3-Clause, see BSD-3-Clause.txt. */
enum {ST0_M=0x030000,ST0_M_64K=0,ST0_M_256K=0x010000,ST0_M_1M=0x020000,ST0_WORD=0x004000,ST0_SEL=0x008000};
static inline void gx_xm_init(GXDSP *s){
	uint32_t adr = s->xoa + s->xba;
	uint32_t mask = 0;

	switch (s->st0 & ST0_M)
	{
	case ST0_M_64K:  mask = 0x0ffff; break;
	case ST0_M_256K: mask = 0x3ffff; break;
	case ST0_M_1M:   mask = 0xfffff; break;
	}
	if (s->st0 & ST0_WORD)
		adr <<= 2;
	else
		adr <<= 1;

	if (!(s->st0 & ST0_SEL))
		adr <<= 1;

	s->xm_adr = adr & mask;
}
static inline void gx_xm_step_read(GXDSP *s){
	uint32_t adr = s->xm_adr;
	uint8_t v = gx_dsp_ext_read(s,adr);
	int done;
	if (s->st0 & ST0_WORD)
	{
		if (s->st0 & ST0_SEL)
		{
			int off = 16 - ((adr & 3) << 3);
			s->txrd = (s->txrd & ~(0xff << off)) | (v << off);
			done = off == 0;
		}
		else
		{
			int off = 20 - ((adr & 7) << 2);
			s->txrd = (s->txrd & ~(0xf << off)) | ((v & 0xf) << off);
			done = off == 0;
		}
	}
	else
	{
		if (s->st0 & ST0_SEL)
		{
			int off = 16 - ((adr & 1) << 3);
			s->txrd = (s->txrd & ~(0xff << off)) | (v << off);
			done = off == 8;
			if (done)
				s->txrd &= 0xffff00;
		}
		else
		{
			int off = 20 - ((adr & 3) << 2);
			s->txrd = (s->txrd & ~(0xf << off)) | ((v & 0xf) << off);
			done = off == 8;
			if (done)
				s->txrd &= 0xffff00;
		}
	}
	if (done)
	{
		s->xrd = s->txrd;
		s->external_phase=0;
		s->xm_adr = 0;
	}
	else
		s->xm_adr = adr+1;
}
static inline void gx_xm_step_write(GXDSP *s){
	uint32_t adr = s->xm_adr;
	uint8_t v;
	int done;
	if (s->st0 & ST0_WORD)
	{
		if (s->st0 & ST0_SEL)
		{
			int off = 16 - ((adr & 3) << 3);
			v = s->xwr >> off;
			done = off == 0;
		}
		else
		{
			int off = 20 - ((adr & 7) << 2);
			v = (s->xwr >> off) & 0xf;
			done = off == 0;
		}
	}
	else
	{
		if (s->st0 & ST0_SEL)
		{
			int off = 16 - ((adr & 1) << 3);
			v = s->xwr >> off;
			done = off == 8;
		}
		else
		{
			int off = 20 - ((adr & 3) << 2);
			v = (s->xwr >> off) & 0xf;
			done = off == 8;
		}
	}
	gx_dsp_ext_write(s,adr,v);
	if (done)
	{
		s->external_phase=0;
		s->xm_adr = 0;
	}
	else
		s->xm_adr = adr+1;
}
static inline int64_t gx_macc_to_output_0(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
	}
	return m;
}
static inline int64_t gx_macc_to_output_1(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m1 = m & 0xfe00000000000ULL;
	if (m1 && m1 != 0xfe00000000000ULL)
		over = true;
	m = (int64_t)((uint64_t)m << 2);

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
	}
	return m;
}
static inline int64_t gx_macc_to_output_2(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m1 = m & 0xff80000000000ULL;
	if (m1 && m1 != 0xff80000000000ULL)
		over = true;
	m = (int64_t)((uint64_t)m << 4);

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
	}
	return m;
}
static inline int64_t gx_macc_to_output_3(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m >>= 8;

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
	}
	return m;
}
static inline int64_t gx_macc_to_output_0s(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
		if (m & 0x8000000000000ULL)
			m = 0xffff800000000000ULL;
		else
			m = 0x00007fffffffffffULL;
	}
	return m;
}
static inline int64_t gx_macc_to_output_1s(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m1 = m & 0xfe00000000000ULL;
	if (m1 && m1 != 0xfe00000000000ULL)
		over = true;
	m = (int64_t)((uint64_t)m << 2);

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
		if (m & 0x8000000000000ULL)
			m = 0xffff800000000000ULL;
		else
			m = 0x00007fffffffffffULL;
	}
	return m;
}
static inline int64_t gx_macc_to_output_2s(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m1 = m & 0xff80000000000ULL;
	if (m1 && m1 != 0xff80000000000ULL)
		over = true;
	m = (int64_t)((uint64_t)m << 4);

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
		if (m & 0x8000000000000ULL)
			m = 0xffff800000000000ULL;
		else
			m = 0x00007fffffffffffULL;
	}
	return m;
}
static inline int64_t gx_macc_to_output_3s(GXDSP *s, int64_t rounding, uint64_t rmask){
	int64_t m = s->macc_read;
	uint64_t m1;
	int over = false;

	// Overflow detection and shifting
	m >>= 8;

	m = (m + rounding) & rmask;

	// Second overflow detection
	m1 = m & 0xf800000000000ULL;
	if (m1 && m1 != 0xf800000000000ULL)
		over = true;

	// Overflow handling
	if (over)
	{
		s->st1 |= ST1_MOV;
		if (m & 0x8000000000000ULL)
			m = 0xffff800000000000ULL;
		else
			m = 0x00007fffffffffffULL;
	}
	return m;
}
