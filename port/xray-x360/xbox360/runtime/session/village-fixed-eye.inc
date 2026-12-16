    class VillageFixedEye : public CEffectorCam {
        Fvector eye;

    public:
        explicit VillageFixedEye(const Fvector& position) : CEffectorCam(cefDemo,1.f), eye(position) {}

        virtual BOOL Process(Fvector& position, Fvector&, Fvector&, float&, float&, float&)
        {
            position = eye;
            return TRUE;
        }
    };
