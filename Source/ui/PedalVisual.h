#pragma once
// Aparência "de pedal real" de cada efeito: gabinete, pintura, knobs, chaves e serigrafia.
// Visuais ORIGINAIS (cores e combinações próprias, sem marcas nem trade dress de fabricantes).
#include "PedalLookAndFeel.h"

namespace ped
{
enum class Gabinete   { Mini, Padrao, Largo, Duplo, Expressao, Cabecote, Caixa, Combo };
enum class Acabamento { Liso, Fosco, Martelado, Metalico, Sparkle, Escovado, Madeira, Tolex };
enum class EstiloKnob { Saia, Bico, Creme, Aluminio, Davies, Colorido };

struct Visual
{
    Gabinete gab = Gabinete::Padrao;
    juce::Colour cor { 0xff666a72 };
    Acabamento acab = Acabamento::Liso;
    EstiloKnob knob = EstiloKnob::Saia;
    juce::Colour corTexto { 0xffffffff };
    juce::Colour corKnob { 0xffe0614a };          // knob colorido / bico creme
    juce::Colour cor2 { 0x00000000 };             // 2ª cor do gradiente (transparente = sem)
    juce::Colour painel { 0x00000000 };           // painel de controles (transparente = sem)
    juce::Colour faixa { 0x00000000 };            // faixa pintada (transparente = sem)
    const char* rotulo = nullptr;                 // nome curto serigrafado (nulo = nome do efeito)
    bool boca = false;                            // "boca" de violão pintada
    juce::Colour tela { 0xff1d1b19 };             // tecido da frente do alto-falante (caixa/combo)
    int falantes = 0;                             // cones desenhados atrás da tela (0 = nenhum)
};

const Visual& visualDe (const Effect& fx);
juce::Colour corPedal (const Effect& fx);
juce::String rotuloPedal (const Effect& fx);
juce::String descricaoPedal (const Effect& fx);

// Retângulo do gabinete dentro do espaço do pedal (mini é estreito, largo/duplo ocupam tudo).
juce::Rectangle<float> areaGabinete (const Visual& v, juce::Rectangle<float> espaco);
bool eCaixaDeSom (const Visual& v);   // combo/caixa: alça, cantoneiras, liga tocando na tela

// Parâmetro movido pela plataforma de balanço (expressão, wah, volume) ou -1.
int indiceBalanco (const Effect& fx);

// Pintura do gabinete (vai para cache em imagem: texturas são caras de desenhar).
void desenharGabinete (juce::Graphics&, const Visual&, juce::Rectangle<float> r, const juce::String& rotulo,
                       juce::Rectangle<float> areaNome, juce::Rectangle<float> areaPainel, bool comNome = true);

void desenharTela (juce::Graphics&, const Visual&, juce::Rectangle<float> tela);   // tecido + cones do falante
void desenharKnob (juce::Graphics&, EstiloKnob, juce::Point<float> c, float raio, float valor01, juce::Colour corKnob);
void desenharToggle (juce::Graphics&, juce::Point<float> c, float tam, int posicao, int nPosicoes);
void desenharChave3pdt (juce::Graphics&, juce::Point<float> c, float raio, bool pisando);
void desenharLed (juce::Graphics&, juce::Point<float> c, float raio, bool aceso, juce::Colour cor = Paleta::ledLigado);
} // namespace ped
