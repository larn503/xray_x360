#ifndef TRIVIAL_ENCRYPTOR_H
#define TRIVIAL_ENCRYPTOR_H

// before including this file
// you should define at least one of the following macro:
// #define TRIVIAL_ENCRYPTOR_ENCODER
// #define TRIVIAL_ENCRYPTOR_DECODER

#pragma warning(push)
#pragma warning(disable:4995)
#include <malloc.h>
#pragma warning(pop)

//#define trivial_encryptor	temp_stuff

#if defined(_XBOX) && defined(TRIVIAL_ENCRYPTOR_DECODER) && !defined(TRIVIAL_ENCRYPTOR_ENCODER)
# include "../xrCore/xr_le_reader.h"
# include "../xrCore/xr_lz_chunk_policy.h"
#else
# define RUSSIAN_BUILD
#endif

class trivial_encryptor {
private:
	typedef u8					type;
	typedef void*				pvoid;
	typedef const void*			pcvoid;

private:
	enum						{alphabet_size = u32(1 << (8*sizeof(type)))};

private:
	class random32 {
	private:
		u32				m_seed;

	public:
		IC	void		seed	(const u32 &seed)
		{
			m_seed		= seed;
		}

		IC	u32			random	(const u32 &range)
		{
			m_seed		= 0x08088405*m_seed + 1;
			return		(u32(u64(m_seed)*u64(range) >> 32));
		}
	};

    static void shuffle(type* alphabet, u32 seed, u32 rounds)
    {
        for (u32 i = 0; i < alphabet_size; ++i)
            alphabet[i] = type(i);
        random32 rng;
        rng.seed(seed);
        for (u32 i = 0; i < rounds; ++i) {
            const u32 j = rng.random(alphabet_size);
            u32 k = rng.random(alphabet_size);
            while (j == k)
                k = rng.random(alphabet_size);
            std::swap(alphabet[j], alphabet[k]);
        }
    }

#if defined(_XBOX) && defined(TRIVIAL_ENCRYPTOR_DECODER) && !defined(TRIVIAL_ENCRYPTOR_ENCODER)
    // The game language is itself in an archive. Probe each retail index
    // independently, without changing shared state or reading the file twice.
    static bool decode_index(const type* src, u32 size, type* dst,
        u32 seed, u32 rounds, u32 stream_seed)
    {
        type alphabet[alphabet_size], inverse[alphabet_size];
        shuffle(alphabet, seed, rounds);
        for (u32 i = 0; i < alphabet_size; ++i)
            inverse[alphabet[i]] = type(i);

        random32 stream;
        stream.seed(stream_seed);
        type prefix[4];
        for (u32 i = 0; i < sizeof(prefix); ++i)
            prefix[i] = inverse[src[i] ^ stream.random(256)];
        // A record needs at least the two-byte length and four u32 fields.
        const u32 length = xr_read_le32(prefix);
        if (length < 18 || length > XRAY_XBOX_MAX_DECODED_CHUNK)
            return false;

        // Only write after the prefix passes. src and dst normally alias.
        // The caller still checks the bounded LZHUF stream and every record.
        for (u32 i = 0; i < sizeof(prefix); ++i)
            dst[i] = prefix[i];
        for (u32 i = sizeof(prefix); i < size; ++i)
            dst[i] = inverse[src[i] ^ stream.random(256)];
        return true;
    }

public:
    static void decode(pcvoid source, const u32& size, pvoid destination)
    {
        const type* src = static_cast<const type*>(source);
        type* dst = static_cast<type*>(destination);
        if (size < 4) return;
        if (decode_index(src, size, dst, 20091958, 2048, 20031955)) return;
        if (decode_index(src, size, dst, 6011979, 1024, 24031979)) return;
        // The legacy callback returns void. Reject unknown frames before
        // allocating an output buffer, even if the raw bytes resemble a size.
        dst[0] = dst[1] = dst[2] = dst[3] = 0;
    }
};
#else
public:
	static	u32					m_table_iterations;
	static	u32					m_table_seed;
	static	u32					m_encrypt_seed;

#ifdef TRIVIAL_ENCRYPTOR_ENCODER
#	ifdef TRIVIAL_ENCRYPTOR_DECODER
		private: static bool	m_initialized;
#	endif // TRIVIAL_ENCRYPTOR_DECODER
#endif // TRIVIAL_ENCRYPTOR_ENCODER

#ifdef TRIVIAL_ENCRYPTOR_ENCODER
	private: static type		m_alphabet[alphabet_size];
#endif // TRIVIAL_ENCRYPTOR_ENCODER

#ifdef TRIVIAL_ENCRYPTOR_DECODER
	private: static type		m_alphabet_back[alphabet_size];
#endif // TRIVIAL_ENCRYPTOR_DECODER

private:
	IC	static void	initialize		()
	{
	#ifndef TRIVIAL_ENCRYPTOR_ENCODER
		type					*m_alphabet = (type*)_alloca(sizeof(type)*alphabet_size);
	#endif // TRIVIAL_ENCRYPTOR_ENCODER

		shuffle(m_alphabet, m_table_seed, m_table_iterations);

	#ifdef TRIVIAL_ENCRYPTOR_DECODER
		for (u32 i=0; i<alphabet_size; ++i)
			m_alphabet_back[m_alphabet[i]]	= (type)i;
	#endif // TRIVIAL_ENCRYPTOR_DECODER
	}

#ifdef TRIVIAL_ENCRYPTOR_ENCODER
	public:	IC	static void	encode	(pcvoid source, const u32 &source_size, pvoid destination)
	{
#	ifndef TRIVIAL_ENCRYPTOR_DECODER
		static bool m_initialized	= false;
#	endif // TRIVIAL_ENCRYPTOR_DECODER
		if (!m_initialized) {
			initialize			();
			m_initialized		= true;
		}

		random32				temp;
		temp.seed				(m_encrypt_seed);
		const u8				*I = (const u8*)source;
		const u8				*E = (const u8*)source + source_size;
		u8						*J = (u8*)destination;
		for ( ; I != E; ++I, ++J)
			*J					= m_alphabet[*I] ^ type(temp.random(256) & 0xff);
	}
#endif // TRIVIAL_ENCRYPTOR_ENCODER

#ifdef TRIVIAL_ENCRYPTOR_DECODER
	public:	IC	static void	decode	(pcvoid source, const u32 &source_size, pvoid destination)
	{
#	ifndef TRIVIAL_ENCRYPTOR_ENCODER
		static bool m_initialized	= false;
#	endif // TRIVIAL_ENCRYPTOR_ENCODER
		if (!m_initialized) {
			initialize			();
			m_initialized		= true;
		}

		random32				temp;
		temp.seed				(m_encrypt_seed);
		const u8				*I = (const u8*)source;
		const u8				*E = (const u8*)source + source_size;
		u8						*J = (u8*)destination;
		for ( ; I != E; ++I, ++J)
			*J					= m_alphabet_back[(*I) ^ type(temp.random(256) & 0xff)];
	}
#endif // TRIVIAL_ENCRYPTOR_DECODER
};

#ifdef TRIVIAL_ENCRYPTOR_ENCODER
#	ifdef TRIVIAL_ENCRYPTOR_DECODER
		bool trivial_encryptor::m_initialized	= false;
#	endif // TRIVIAL_ENCRYPTOR_DECODER
#endif // TRIVIAL_ENCRYPTOR_ENCODER

#ifdef RUSSIAN_BUILD
	u32	trivial_encryptor::m_table_iterations	= 2048;
	u32	trivial_encryptor::m_table_seed			= 20091958;
	u32	trivial_encryptor::m_encrypt_seed		= 20031955;
#else // RUSSIAN_BUILD
	u32	trivial_encryptor::m_table_iterations	= 1024;
	u32	trivial_encryptor::m_table_seed			= 6011979;
	u32	trivial_encryptor::m_encrypt_seed		= 24031979;
#endif // RUSSIAN_BUILD

#ifdef TRIVIAL_ENCRYPTOR_ENCODER
	trivial_encryptor::type	trivial_encryptor::m_alphabet[trivial_encryptor::alphabet_size];
#endif // TRIVIAL_ENCRYPTOR_ENCODER

#ifdef TRIVIAL_ENCRYPTOR_DECODER
	trivial_encryptor::type	trivial_encryptor::m_alphabet_back[trivial_encryptor::alphabet_size];
#endif // TRIVIAL_ENCRYPTOR_DECODER

#endif // Xbox retail index decoder

#endif // TRIVIAL_ENCRYPTOR_H